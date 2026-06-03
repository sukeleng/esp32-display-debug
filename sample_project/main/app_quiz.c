#include "app_quiz.h"
#include "app_state.h"
#include "display.h"
#include "buttons.h"
#include "network.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>
#include <stdio.h>

static bool s_active = false;
static char s_role[4] = "Stu";
static int  s_uid  = 1;
static char s_sent_ans[20] = "";

void app_quiz_enter(const char *role, int uid) {
    strncpy(s_role, role, sizeof(s_role) - 1);
    s_uid = uid;
    s_sent_ans[0] = 0;
    s_active = true;
}

bool app_quiz_is_active(void) { return s_active; }

void app_quiz_exit(void) { s_active = false; }

// ======== shu zi shu ru ========
#define MAX_DIGITS 15
static char num_chars[MAX_DIGITS];
static int  num_cursor = MAX_DIGITS - 1;
static const char char_set[] = "0123456789.: ";

static void num_input_reset(void) {
    for (int i = 0; i < MAX_DIGITS - 1; i++) num_chars[i] = ' ';
    num_chars[MAX_DIGITS - 1] = '0';
    num_cursor = MAX_DIGITS - 1;
}

static void render_choice(void) {
    display_clear();
    display_draw_string(24, 0, "=== Xuan Ze Ti ===");
    display_draw_string(10, 20, "^ A      B v");
    display_draw_string(10, 38, "< C      D >");
    if (s_sent_ans[0]) {
        char buf[32];
        snprintf(buf, sizeof(buf), "Yi Fa: %s", s_sent_ans);
        display_draw_string(18, 52, buf);
    }
}

static void render_tf(void) {
    display_clear();
    display_draw_string(24, 0, "=== Pan Duan ===");
    display_draw_string(10, 22, "^ True");
    display_draw_string(10, 40, "v False");
    if (s_sent_ans[0]) {
        char buf[32];
        snprintf(buf, sizeof(buf), "Yi Fa: %s", s_sent_ans);
        display_draw_string(18, 54, buf);
    }
}

static void render_num(void) {
    display_clear();
    display_draw_string(34, 0, "Shu Zi");

    int start_x = (128 - (MAX_DIGITS * 8)) / 2;
    for (int i = 0; i < MAX_DIGITS; i++) {
        char tmp[2] = {num_chars[i], 0};
        display_draw_string(start_x + i * 8, 22, tmp);
    }
    int cx = start_x + num_cursor * 8;
    display_draw_line(cx, 38, cx + 6, 38);

    display_draw_string(8, 42, "^v gai < > yi");
    display_draw_string(16, 52, "OK = fa song");
    if (s_sent_ans[0]) {
        char buf[32];
        snprintf(buf, sizeof(buf), "Yi Fa: %s", s_sent_ans);
        display_draw_string(10, 56, buf);
    }
}

void app_quiz_run(QueueHandle_t btn_q, const char *role, int uid) {
    if (!s_active) {
        app_quiz_enter(role, uid);
        num_input_reset();
    }

    quiz_type_t qt = network_get_quiz_type();

    if (qt == QUIZ_NONE) {
        display_clear();
        display_draw_string(14, 20, "Waiting teacher...");
        return;
    }

    if (qt == QUIZ_CHOICE) render_choice();
    else if (qt == QUIZ_TF) render_tf();
    else render_num();

    button_id_t btn;
    while (xQueueReceive(btn_q, &btn, 0) == pdTRUE) {
        if (btn == BUTTON_BACK) {
            s_active = false;
            return;
        }

        if (qt == QUIZ_CHOICE) {
            if      (btn == BUTTON_UP)    { network_send_answer("A", s_role, s_uid); strcpy(s_sent_ans, "A"); }
            else if (btn == BUTTON_DOWN)  { network_send_answer("B", s_role, s_uid); strcpy(s_sent_ans, "B"); }
            else if (btn == BUTTON_LEFT)  { network_send_answer("C", s_role, s_uid); strcpy(s_sent_ans, "C"); }
            else if (btn == BUTTON_RIGHT) { network_send_answer("D", s_role, s_uid); strcpy(s_sent_ans, "D"); }
        } else if (qt == QUIZ_TF) {
            if      (btn == BUTTON_UP)   { network_send_answer("True", s_role, s_uid);  strcpy(s_sent_ans, "True"); }
            else if (btn == BUTTON_DOWN) { network_send_answer("False", s_role, s_uid); strcpy(s_sent_ans, "False"); }
        } else if (qt == QUIZ_NUM) {
            if (btn == BUTTON_LEFT)  num_cursor = (num_cursor > 0) ? num_cursor - 1 : 0;
            if (btn == BUTTON_RIGHT) num_cursor = (num_cursor < MAX_DIGITS - 1) ? num_cursor + 1 : MAX_DIGITS - 1;
            if (btn == BUTTON_UP) {
                const char *p = strchr(char_set, num_chars[num_cursor]);
                int idx = (p) ? (int)(p - char_set) : 0;
                int len = (int)strlen(char_set);
                num_chars[num_cursor] = char_set[(idx + 1) % len];
            }
            if (btn == BUTTON_DOWN) {
                const char *p = strchr(char_set, num_chars[num_cursor]);
                int idx = (p) ? (int)(p - char_set) : 0;
                int len = (int)strlen(char_set);
                num_chars[num_cursor] = char_set[(idx - 1 + len) % len];
            }
            if (btn == BUTTON_CONFIRM) {
                char ans[MAX_DIGITS + 1] = {0};
                int j = 0;
                for (int i = 0; i < MAX_DIGITS; i++)
                    if (num_chars[i] != ' ') ans[j++] = num_chars[i];
                if (j == 0) { ans[0] = '0'; j = 1; }
                ans[j] = 0;
                network_send_answer(ans, s_role, s_uid);
                snprintf(s_sent_ans, sizeof(s_sent_ans), "%s", ans);
            }
        }
    }
}
