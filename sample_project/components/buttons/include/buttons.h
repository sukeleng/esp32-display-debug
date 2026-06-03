#ifndef _BUTTONS_H_
#define _BUTTONS_H_

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// 1. 定义 6 颗按键的 ID
typedef enum {
    BUTTON_UP = 0,
    BUTTON_DOWN,
    BUTTON_LEFT,
    BUTTON_RIGHT,
    BUTTON_CONFIRM,
    BUTTON_BACK,
    BUTTON_MAX
} button_id_t;

// 2. 获取按键队列句柄，供应用层消费
QueueHandle_t button_get_queue(void);

// 3. 按键初始化函数
esp_err_t buttons_init(void);

#endif // _BUTTONS_H_