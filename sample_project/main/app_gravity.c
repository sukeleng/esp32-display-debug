#include "app_gravity.h"
#include "app_state.h"
#include "display.h"
#include "msa311.h"
#include "buttons.h"
#include "app_menu.h"
#include <stdio.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64

static bool s_active = false;

void app_gravity_enter(void) {
    msa311_init(21, 22);
    s_active = true;
}

void app_gravity_exit(void) {
    s_active = false;
}

void app_gravity_run(QueueHandle_t btn_q) {
    if (!s_active) return;

    display_clear();
    display_draw_string(28, 30, "⚽ 重力小球");
    vTaskDelay(pdMS_TO_TICKS(500));

    float ball_x = (float)SCREEN_WIDTH / 2.0f;
    float ball_y = (float)SCREEN_HEIGHT / 2.0f;
    float vx = 0.0f, vy = 0.0f;
    const float sens = 1.5f;
    const float fric = 0.90f;
    float ax, ay, az;
    char dbg[24];

    while (s_active && app_menu_get_state() == STATE_GRAVITY_BALL) {
        button_id_t btn;
        if (xQueueReceive(btn_q, &btn, 0) == pdTRUE) {
            if (btn == BUTTON_BACK) {
                s_active = false;
                app_menu_set_state(STATE_MENU);
                app_menu_render();
                return;
            }
        }

        msa311_read_accel(&ax, &ay, &az);
        vx += (-ax) * sens;
        vy += (-ay) * sens;
        vx *= fric;
        vy *= fric;
        ball_x += vx;
        ball_y += vy;

        if (ball_x < 3)  { ball_x = 3;  vx = 0; }
        if (ball_x > SCREEN_WIDTH - 3)  { ball_x = SCREEN_WIDTH - 3;  vx = 0; }
        if (ball_y < 14) { ball_y = 14; vy = 0; }
        if (ball_y > SCREEN_HEIGHT - 3) { ball_y = SCREEN_HEIGHT - 3; vy = 0; }

        display_clear();
        snprintf(dbg, sizeof(dbg), "X:%+.1f Y:%+.1f", ax, ay);
        display_draw_string(4, 0, dbg);
        int px = (int)ball_x, py = (int)ball_y;
        display_draw_box(px, py, 3, 3);
        display_draw_string(30, 50, "返回键退出");

        vTaskDelay(pdMS_TO_TICKS(30));
    }
    s_active = false;
}
