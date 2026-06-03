#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

// 进入重力小球（内部初始化 MSA311）
void app_gravity_enter(void);

// 每帧运行
void app_gravity_run(QueueHandle_t btn_q);

// 退出
void app_gravity_exit(void);

#ifdef __cplusplus
}
#endif
