#include "display.h"
#include "esp_log.h"
#include "u8g2.h"

// 包含依赖库的硬件 I2C 头文件
#include "esp32_hw_i2c.h" 

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "U8G2_DISPLAY"

// 绑定你的开发板硬件引脚
#define I2C_MASTER_SDA_IO           4    
#define I2C_MASTER_SCL_IO           15   

static u8g2_t u8g2; // 声明全局的 U8g2 结构体句柄

// 【解耦关键修复】：将上下文作为 display 组件内部的静态生存周期变量，彻底避开 user_ptr 结构体限制
static u8g2_esp32_i2c_ctx_t g_i2c_ctx; 

// 后台独立刷新任务
static void display_refresh_task(void *pvParameters) {
    while (1) {
        u8g2_SendBuffer(&u8g2);
        vTaskDelay(pdMS_TO_TICKS(100)); 
    }
}

esp_err_t display_init(void) {
    ESP_LOGI(TAG, "Init nixy4/u8g2...");

    // 1. 获取默认配置并绑定引脚
    u8g2_esp32_i2c_config_t i2c_cfg = U8G2_ESP32_I2C_CONFIG_DEFAULT();
    i2c_cfg.sda_pin = I2C_MASTER_SDA_IO;
    i2c_cfg.scl_pin = I2C_MASTER_SCL_IO;
    i2c_cfg.clk_hz = 100000;
    i2c_cfg.dev_addr_7bit = 0x3C;

    g_i2c_ctx.cfg = i2c_cfg;
    u8g2_esp32_i2c_set_default_context(&g_i2c_ctx);

    // 2. 手动初始化 I2C（提前发现问题）
    esp_err_t i2c_err = u8g2_esp32_i2c_set_default_context(&g_i2c_ctx);
    ESP_LOGI(TAG, "I2C context set, err=%d", i2c_err);

    // 3. Setup u8g2
    u8g2_Setup_ssd1306_i2c_128x64_noname_f(
        &u8g2,
        U8G2_R0,
        u8x8_byte_esp32_hw_i2c,
        u8x8_gpio_and_delay_esp32_i2c
    );

    // 4. 初始化并测试
    u8g2_InitDisplay(&u8g2);
    u8g2_SetPowerSave(&u8g2, 0);
    
    // 5. 用内置字体直接画测试画面（不用 DrawUTF8）
    u8g2_ClearBuffer(&u8g2);
    u8g2_SetFont(&u8g2, u8g2_font_6x10_tf);
    u8g2_DrawStr(&u8g2, 0, 10, "OLED OK");
    u8g2_DrawStr(&u8g2, 0, 25, "SDA=4 SCL=15");
    u8g2_DrawStr(&u8g2, 0, 40, "Addr=0x3C");
    u8g2_SendBuffer(&u8g2);
    ESP_LOGI(TAG, "Test frame sent");

    vTaskDelay(pdMS_TO_TICKS(2000));

    // 6. 启动后台刷新
    xTaskCreate(display_refresh_task, "u8g2_refresh", 4096, NULL, 2, NULL);

    ESP_LOGI(TAG, "Display init done");
    return ESP_OK;
}

void display_clear(void) {
    u8g2_ClearBuffer(&u8g2); 
}

void display_draw_string(int x, int y, const char *str) {
    u8g2_DrawStr(&u8g2, x, y + 10, str);
}

void display_draw_line(int x0, int y0, int x1, int y1) {
    u8g2_DrawLine(&u8g2, x0, y0, x1, y1);
}

void display_draw_box(int x, int y, int w, int h) {
    u8g2_DrawBox(&u8g2, x, y, w, h);
}