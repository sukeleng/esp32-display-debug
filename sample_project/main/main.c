#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "display.h"
#include "bsp_hardware.h"
#include "buttons.h"
#include "network.h"
#include "esp_log.h"

#include "app_state.h"
#include "app_menu.h"
#include "app_gravity.h"
#include "app_blood.h"
#include "app_quiz.h"
#include "app_bind.h"

#define TAG_APP "app_main"

void app_main(void) {
    // 1. 初始化硬件 + 网络
    display_init();
    bsp_hardware_init();
    buttons_init();
    network_init();

    ESP_LOGI(TAG_APP, "System boot");
    app_menu_render();

    QueueHandle_t btn_q = button_get_queue();

    while (1) {
        // ★ UDP 教师端指令检查
        if (network_poll()) {
            if (!network_is_quiz_forced()) {
                network_send_ack(app_bind_get_role(), app_bind_get_uid());
            }
            // 教师强制进入答题
            if (network_is_quiz_forced() && app_menu_get_state() != STATE_QUIZ) {
                app_quiz_enter(app_bind_get_role(), app_bind_get_uid());
                app_menu_set_state(STATE_QUIZ);
            }
            // 教师结束答题
            if (!network_is_quiz_forced() && app_menu_get_state() == STATE_QUIZ) {
                app_quiz_exit();
                app_menu_set_state(STATE_MENU);
                app_menu_render();
            }
        }

        // ★ 按键处理
        button_id_t btn;
        if (xQueueReceive(btn_q, &btn, pdMS_TO_TICKS(50)) == pdTRUE) {
            app_state_t st = app_menu_get_state();

            switch (st) {
            case STATE_MENU:
                if (btn == BUTTON_CONFIRM) {
                    int sel = app_menu_get_selection();
                    if (sel == 0) {
                        // 重力小球
                        app_gravity_enter();
                        app_menu_set_state(STATE_GRAVITY_BALL);
                    } else if (sel == 1) {
                        // 血氧心率
                        if (app_blood_init()) {
                            app_menu_set_state(STATE_BLOOD_OXYGEN);
                        } else {
                            display_clear();
                            display_draw_string(16, 30, "血氧模块异常!");
                            vTaskDelay(pdMS_TO_TICKS(2000));
                            app_menu_render();
                        }
                    } else if (sel == 2) {
                        // 答题系统
                        app_quiz_enter(app_bind_get_role(), app_bind_get_uid());
                        app_menu_set_state(STATE_QUIZ);
                    } else if (sel == 3) {
                        // 身份绑定
                        app_menu_set_state(STATE_BIND);
                    }
                } else {
                    app_menu_handle_button(btn);
                }
                break;

            case STATE_GRAVITY_BALL:
                if (btn == BUTTON_BACK) {
                    app_gravity_exit();
                    app_menu_set_state(STATE_MENU);
                    app_menu_render();
                }
                break;

            case STATE_BLOOD_OXYGEN:
                if (btn == BUTTON_BACK) {
                    app_blood_deinit();
                    app_menu_set_state(STATE_MENU);
                    app_menu_render();
                }
                break;

            case STATE_QUIZ:
                if (btn == BUTTON_BACK) {
                    app_quiz_exit();
                    app_menu_set_state(STATE_MENU);
                    app_menu_render();
                }
                break;

            case STATE_BIND:
                break; // BIND 内部自行处理按键
            }
        }

        // ★ 各状态持续刷新
        switch (app_menu_get_state()) {
        case STATE_GRAVITY_BALL:
            app_gravity_run(btn_q);
            break;
        case STATE_BLOOD_OXYGEN:
            app_blood_render();
            vTaskDelay(pdMS_TO_TICKS(500));
            break;
        case STATE_QUIZ:
            app_quiz_run(btn_q, app_bind_get_role(), app_bind_get_uid());
            vTaskDelay(pdMS_TO_TICKS(80));
            break;
        case STATE_BIND:
            app_bind_run();
            app_menu_set_state(STATE_MENU);
            app_menu_render();
            break;
        case STATE_MENU:
            vTaskDelay(pdMS_TO_TICKS(50));
            break;
        }
    }
}