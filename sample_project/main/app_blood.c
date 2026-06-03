#include "app_blood.h"
#include "app_state.h"
#include "display.h"
#include "max30102.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>

// 前向声明
extern app_state_t app_menu_get_state(void);

#define TAG_BLOOD "app_blood"
#define RING_SIZE  MAX30102_BUF_SIZE
#define WIN_SIZE   40

// ---- 环形缓冲（给 SpO2 用） ----
static uint32_t s_red_ring[RING_SIZE] = {0};
static uint32_t s_ir_ring[RING_SIZE]  = {0};
static int      s_ring_head = 0;
static int      s_ring_count = 0;

// ---- 心率结果 ----
static int   s_last_hr  = 0;
static int   s_last_spo2 = 0;
static bool  s_hr_valid  = false;
static bool  s_spo2_valid = false;
static int   s_sample_total = 0;    // 诊断：累计采样数
static uint32_t s_last_red = 0;     // 诊断：最近一次 RED 值

// ---- 过零检测 ----
static uint32_t s_red_win[WIN_SIZE];
static int      s_win_pos = 0, s_win_fill = 0;
static uint32_t s_red_max = 0, s_red_min = UINT32_MAX;
static bool     s_above_mid = false;
static int64_t  s_last_beat_us = 0;
static int64_t  s_beat_intervals[5];
static int      s_beat_ival_cnt = 0;

// ---- 内部函数 ----
static void ring_push(uint32_t red, uint32_t ir) {
    s_red_ring[s_ring_head] = red;
    s_ir_ring[s_ring_head]  = ir;
    s_ring_head = (s_ring_head + 1) % RING_SIZE;
    if (s_ring_count < RING_SIZE) s_ring_count++;
}

static int ring_copy(uint32_t *red_out, uint32_t *ir_out) {
    if (s_ring_count == 0) return 0;
    int start = (s_ring_count < RING_SIZE) ? 0 : s_ring_head;
    for (int i = 0; i < s_ring_count; i++) {
        int idx = (start + i) % RING_SIZE;
        red_out[i] = s_red_ring[idx];
        ir_out[i]  = s_ir_ring[idx];
    }
    return s_ring_count;
}

// ---- 采集任务 ----
static void collect_task(void *pv) {
    // 重置所有状态
    s_ring_head = 0; s_ring_count = 0;
    s_last_hr = 0; s_last_spo2 = 0;
    s_hr_valid = false; s_spo2_valid = false;
    s_win_pos = 0; s_win_fill = 0;
    s_red_max = 0; s_red_min = UINT32_MAX;
    s_above_mid = false; s_last_beat_us = 0; s_beat_ival_cnt = 0;
    s_sample_total = 0; s_last_red = 0;
    memset(s_red_win, 0, sizeof(s_red_win));
    memset(s_beat_intervals, 0, sizeof(s_beat_intervals));

    int spo2_tick = 0;

    while (app_menu_get_state() == STATE_BLOOD_OXYGEN) {
        uint32_t red, ir;
        if (max30102_read_sample(&red, &ir)) {
            s_sample_total++;
            s_last_red = red;
            ring_push(red, ir);

            // 滑动窗口过零检测
            s_red_win[s_win_pos] = red;
            s_win_pos = (s_win_pos + 1) % WIN_SIZE;
            if (s_win_fill < WIN_SIZE) s_win_fill++;

            if (s_win_fill >= WIN_SIZE) {
                s_red_max = 0;
                s_red_min = UINT32_MAX;
                for (int i = 0; i < WIN_SIZE; i++) {
                    if (s_red_win[i] > s_red_max) s_red_max = s_red_win[i];
                    if (s_red_win[i] < s_red_min) s_red_min = s_red_win[i];
                }

                uint32_t amp = s_red_max - s_red_min;
                if (amp < 50) {   // 降低阈值，更容易检测到手指
                    s_above_mid = false;
                    s_hr_valid = false;
                } else {
                    uint32_t mid = (s_red_max + s_red_min) / 2;
                    bool now_above = (red > mid);

                    if (!s_above_mid && now_above) {
                        int64_t now_us = esp_timer_get_time();
                        if (s_last_beat_us > 0) {
                            int64_t ival_ms = (now_us - s_last_beat_us) / 1000;
                            if (ival_ms > 300 && ival_ms < 2000) {
                                s_beat_intervals[s_beat_ival_cnt % 5] = ival_ms;
                                s_beat_ival_cnt++;
                                int n = (s_beat_ival_cnt < 5) ? s_beat_ival_cnt : 5;
                                int64_t sum = 0;
                                for (int i = 0; i < n; i++) sum += s_beat_intervals[i];
                                int hr = (int)(60000 / (sum / n));
                                if (hr >= 30 && hr <= 220) {
                                    s_last_hr = hr;
                                    s_hr_valid = true;
                                }
                            }
                        }
                        s_last_beat_us = now_us;
                    }
                    s_above_mid = now_above;
                }
            }

            // 定期 SpO2
            spo2_tick++;
            if (spo2_tick >= 100) {
                spo2_tick = 0;
                if (s_ring_count >= 50) {
                    uint32_t red_buf[RING_SIZE], ir_buf[RING_SIZE];
                    int n = ring_copy(red_buf, ir_buf);
                    max30102_result_t res = max30102_calc_hr_spo2(ir_buf, red_buf, n);
                    if (res.spo2_valid) {
                        s_last_spo2 = res.spo2;
                        s_spo2_valid = true;
                    }
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    vTaskDelete(NULL);
}

// ---- 公开 API ----
bool app_blood_init(void) {
    esp_err_t ret = max30102_init(I2C_NUM_1, GPIO_NUM_21, GPIO_NUM_22);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG_BLOOD, "MAX30102 init failed!");
        return false;
    }
    ESP_LOGI(TAG_BLOOD, "MAX30102 OK, starting collect task");
    xTaskCreate(collect_task, "blood_collect", 4096, NULL, 3, NULL);
    return true;
}

void app_blood_deinit(void) {
    // 状态切换让采集任务退出
    vTaskDelay(pdMS_TO_TICKS(100));
    max30102_deinit();
}

void app_blood_render(void) {
    display_clear();
    display_draw_string(32, 0, "Heart/SpO2");

    char buf[32];
    snprintf(buf, sizeof(buf), "Smp:%d R:%lu", s_sample_total, s_last_red);
    display_draw_string(2, 12, buf);

    if (s_hr_valid) {
        snprintf(buf, sizeof(buf), "HR: %d bpm", s_last_hr);
    } else {
        snprintf(buf, sizeof(buf), "HR: detecting...");
    }
    display_draw_string(8, 26, buf);

    if (s_spo2_valid) {
        snprintf(buf, sizeof(buf), "SpO2: %d %%", s_last_spo2);
    } else {
        snprintf(buf, sizeof(buf), "SpO2: detecting...");
    }
    display_draw_string(8, 42, buf);

    display_draw_string(34, 54, "Back=Exit");
}
