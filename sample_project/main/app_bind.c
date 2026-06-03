#include "app_bind.h"
#include "app_state.h"
#include "display.h"
#include "buttons.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <string.h>
#include <stdio.h>

static char s_role[4] = "Stu";
static int  s_uid = 1;

const char *app_bind_get_role(void) { return s_role; }
int app_bind_get_uid(void) { return s_uid; }

static void load_from_nvs(void) {
    nvs_handle_t h;
    if (nvs_open("config", NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(s_role);
        nvs_get_str(h, "role", s_role, &len);
        uint8_t v;
        if (nvs_get_u8(h, "uid", &v) == ESP_OK) s_uid = v;
        nvs_close(h);
    }
}

static void save_to_nvs(void) {
    nvs_handle_t h;
    if (nvs_open("config", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "role", s_role);
        nvs_set_u8(h, "uid", s_uid);
        nvs_commit(h);
        nvs_close(h);
    }
}

void app_bind_run(void) {
    load_from_nvs();

    const char *roles[] = {"Stu", "Grp", "Tch"};
    const char *role_names[] = {"Student", "Group", "Teacher"};
    int r_idx = 0;
    for (int i = 0; i < 3; i++) {
        if (strcmp(s_role, roles[i]) == 0) { r_idx = i; break; }
    }

    int cursor = 0;
    QueueHandle_t q = button_get_queue();

    while (1) {
        display_clear();
        display_draw_string(24, 0, "--- Bind ID ---");

        char buf[32];
        snprintf(buf, sizeof(buf), "%s Role: %s",
                 (cursor == 0) ? ">" : " ", role_names[r_idx]);
        display_draw_string(0, 18, buf);

        snprintf(buf, sizeof(buf), "%s ID  : %d",
                 (cursor == 1) ? ">" : " ", s_uid);
        display_draw_string(0, 34, buf);

        display_draw_string(18, 50, "OK=Save  Back=Exit");

        button_id_t btn;
        if (xQueueReceive(q, &btn, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (btn == BUTTON_LEFT || btn == BUTTON_RIGHT) cursor = 1 - cursor;
            if (btn == BUTTON_UP) {
                if (cursor == 0) r_idx = (r_idx + 1) % 3;
                else s_uid = (s_uid < 99) ? s_uid + 1 : 1;
            }
            if (btn == BUTTON_DOWN) {
                if (cursor == 0) r_idx = (r_idx - 1 + 3) % 3;
                else s_uid = (s_uid > 1) ? s_uid - 1 : 99;
            }
            if (btn == BUTTON_CONFIRM) {
                strcpy(s_role, roles[r_idx]);
                save_to_nvs();
                display_clear();
                display_draw_string(30, 28, "Saved!");
                vTaskDelay(pdMS_TO_TICKS(800));
                break;
            }
            if (btn == BUTTON_BACK) break;
        }
    }
}
