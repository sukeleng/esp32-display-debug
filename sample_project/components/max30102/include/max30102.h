#pragma once
#include "esp_err.h"
#include "driver/i2c.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX30102_I2C_ADDR  0x57
#define MAX30102_BUF_SIZE  100

// 初始化 MAX30102（使用旧版 I2C API，兼容 ESP-IDF v5.2）
esp_err_t max30102_init(i2c_port_t port, gpio_num_t sda, gpio_num_t scl);

// 反初始化
void max30102_deinit(void);

// 读取单组 RED+IR 样本
bool max30102_read_sample(uint32_t *red, uint32_t *ir);

// 批量读取
int max30102_read_samples(uint32_t *red_buf, uint32_t *ir_buf, int max_count);

// 读取温度
esp_err_t max30102_read_temp(float *temp_c);

// FIFO 样本数
uint8_t max30102_get_fifo_count(void);

// 心率血氧计算结果
typedef struct {
    int heart_rate;
    int spo2;
    bool hr_valid;
    bool spo2_valid;
} max30102_result_t;

max30102_result_t max30102_calc_hr_spo2(const uint32_t *ir_buf, const uint32_t *red_buf, int buf_len);

#ifdef __cplusplus
}
#endif
