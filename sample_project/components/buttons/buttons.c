#include <stdio.h>
#include <stdint.h>
#include "buttons.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/task.h"  // 确保 xTaskGetTickCountFromISR 宏或函数完整声明

#define TAG "BUTTON_DRIVER"

// 硬件引脚绑定（严格对应你的开发板）
static const gpio_num_t button_pins[BUTTON_MAX] = {
    [BUTTON_UP]      = GPIO_NUM_12,
    [BUTTON_DOWN]    = GPIO_NUM_13,
    [BUTTON_LEFT]    = GPIO_NUM_14,
    [BUTTON_RIGHT]   = GPIO_NUM_18,
    [BUTTON_CONFIRM] = GPIO_NUM_5,
    [BUTTON_BACK]    = GPIO_NUM_19
};

static QueueHandle_t button_evt_queue = NULL;
static uint32_t last_interrupt_time[BUTTON_MAX] = {0};

// 硬件中断服务程序 (ISR)
static void IRAM_ATTR button_isr_handler(void *arg) {
    uint32_t button_id = (uint32_t)arg;
    uint32_t current_time = xTaskGetTickCountFromISR();
    
    // 软件消抖：限制 20ms 内的硬件抖动
    if ((current_time - last_interrupt_time[button_id]) > pdMS_TO_TICKS(20)) {
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        
        // 异步向队列投递键值
        xQueueSendFromISR(button_evt_queue, &button_id, &xHigherPriorityTaskWoken);
        
        // 修正：在 ESP-IDF 的 FreeRTOS 中，此宏必须传入 xHigherPriorityTaskWoken 变量
        if (xHigherPriorityTaskWoken) {
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
    last_interrupt_time[button_id] = current_time;
}

QueueHandle_t button_get_queue(void) {
    return button_evt_queue;
}

esp_err_t buttons_init(void) {
    // 1. 创建深度为 10 的队列
    button_evt_queue = xQueueCreate(10, sizeof(uint32_t));
    if (button_evt_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create button queue");
        return ESP_FAIL;
    }

    // 2. 动态计算所有按键引脚的掩码
    uint64_t pin_mask = 0;
    for (int i = 0; i < BUTTON_MAX; i++) {
        pin_mask |= (1ULL << button_pins[i]);
    }

    // 3. 默认配置：全键盘内部上拉，下降沿触发（按键接 GND 适用）
    gpio_config_t io_conf = {
        .pin_bit_mask = pin_mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    
    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) return err;

    // 4. 挂载全局中断服务程序
    err = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err; 
    }

    // 5. 为每一颗物理按键注册独立的中断上下文数据
    for (uint32_t i = 0; i < BUTTON_MAX; i++) {
        gpio_isr_handler_add(button_pins[i], button_isr_handler, (void *)i);
    }

    ESP_LOGI(TAG, "6 Buttons with secure ISR & Debounce initialized.");
    return ESP_OK;
}