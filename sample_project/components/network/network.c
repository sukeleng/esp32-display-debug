#include "network.h"
#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

static const char *TAG = "net";

#define WIFI_SSID   "OPPO Reno8"
#define WIFI_PASS   "opporeno"
#define UDP_PORT    8080

static int s_sock = -1;
static char s_teacher_ip[16] = {0};
static quiz_type_t s_quiz_type = QUIZ_NONE;
static bool s_quiz_forced = false;
static EventGroupHandle_t s_wifi_evt;

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START)
        esp_wifi_connect();
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        xEventGroupSetBits(s_wifi_evt, BIT0);
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        esp_wifi_connect();
}

esp_err_t network_init(void) {
    nvs_flash_init();
    s_wifi_evt = xEventGroupCreate();

    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL);

    wifi_config_t wcfg = { .sta = { .ssid = WIFI_SSID, .password = WIFI_PASS } };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wcfg);
    esp_wifi_start();

    // 等 WiFi 连上
    xEventGroupWaitBits(s_wifi_evt, BIT0, pdFALSE, pdTRUE, pdMS_TO_TICKS(10000));

    // 创建 UDP socket
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(UDP_PORT), .sin_addr.s_addr = htonl(INADDR_ANY) };
    bind(s_sock, (struct sockaddr *)&addr, sizeof(addr));

    // 设为非阻塞
    int flags = fcntl(s_sock, F_GETFL, 0);
    fcntl(s_sock, F_SETFL, flags | O_NONBLOCK);

    ESP_LOGI(TAG, "WiFi+UDP ready on port %d", UDP_PORT);
    return ESP_OK;
}

bool network_is_connected(void) {
    return s_sock >= 0;
}

const char *network_get_teacher_ip(void) {
    return s_teacher_ip;
}

bool network_poll(void) {
    if (s_sock < 0) return false;
    char buf[128];
    struct sockaddr_in from;
    socklen_t len = sizeof(from);
    int n = recvfrom(s_sock, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &len);
    if (n <= 0) return false;
    buf[n] = 0;

    // 记录教师 IP
    snprintf(s_teacher_ip, sizeof(s_teacher_ip), "%s", inet_ntoa(from.sin_addr));

    if (strncmp(buf, "CMD:PING", 8) == 0) {
        return true;  // 外部处理 ACK
    }
    if (strncmp(buf, "CMD:START_QUIZ:", 15) == 0) {
        const char *t = buf + 15;
        if (strstr(t, "CHOICE")) s_quiz_type = QUIZ_CHOICE;
        else if (strstr(t, "TF")) s_quiz_type = QUIZ_TF;
        else if (strstr(t, "NUM")) s_quiz_type = QUIZ_NUM;
        s_quiz_forced = true;
        ESP_LOGI(TAG, "Quiz start: %s", t);
        return true;
    }
    if (strcmp(buf, "CMD:STOP_QUIZ") == 0) {
        s_quiz_type = QUIZ_NONE;
        s_quiz_forced = false;
        ESP_LOGI(TAG, "Quiz stop");
        return true;
    }
    return false;
}

quiz_type_t network_get_quiz_type(void) { return s_quiz_type; }
bool network_is_quiz_forced(void) { return s_quiz_forced; }

void network_send_ack(const char *role, int uid) {
    if (s_sock < 0 || !s_teacher_ip[0]) return;
    char msg[64];
    snprintf(msg, sizeof(msg), "ONLINE:ACK:%s:%d", role, uid);
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(UDP_PORT) };
    inet_aton(s_teacher_ip, &to.sin_addr);
    sendto(s_sock, msg, strlen(msg), 0, (struct sockaddr *)&to, sizeof(to));
}

void network_send_answer(const char *ans, const char *role, int uid) {
    if (s_sock < 0 || !s_teacher_ip[0]) return;
    char msg[64];
    snprintf(msg, sizeof(msg), "ANS:%s:%s:%d", ans, role, uid);
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(UDP_PORT) };
    inet_aton(s_teacher_ip, &to.sin_addr);
    sendto(s_sock, msg, strlen(msg), 0, (struct sockaddr *)&to, sizeof(to));
}