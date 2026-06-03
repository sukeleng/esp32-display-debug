#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// 初始化血氧模块（I2C + 启动采集任务）
bool app_blood_init(void);

// 反初始化（休眠芯片 + 释放 I2C）
void app_blood_deinit(void);

// 渲染血氧界面到屏幕
void app_blood_render(void);

#ifdef __cplusplus
}
#endif
