#include "msa311.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "esp_log.h"

static const char *TAG = "msa311";
static int s_sda_pin = -1;
static int s_scl_pin = -1;

// MSA301 / MSA311 7 位 I2C 从机地址
#define ADDR_MSA301   0x26
#define ADDR_MSA311   0x62

// 加速度数据寄存器起点（MSA301 和 MSA311 兼容）
#define REG_ACC_X_L   0x02

// 电源/模式控制寄存器
#define REG_POWER_MODE 0x11

// 当前检测到的芯片类型
typedef enum { CHIP_NONE, CHIP_MSA301, CHIP_MSA311 } chip_type_t;
static chip_type_t s_chip_type = CHIP_NONE;  

// ======================== GPIO 模拟 I2C 底层 ========================

static void local_i2c_delay(void) { esp_rom_delay_us(8); }

static void local_i2c_start(void) {
    gpio_set_direction(s_sda_pin, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_level(s_sda_pin, 1); gpio_set_level(s_scl_pin, 1); local_i2c_delay();
    gpio_set_level(s_sda_pin, 0); local_i2c_delay();
    gpio_set_level(s_scl_pin, 0); local_i2c_delay();
}

static void local_i2c_stop(void) {
    gpio_set_direction(s_sda_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(s_sda_pin, 0); gpio_set_level(s_scl_pin, 1); local_i2c_delay();
    gpio_set_direction(s_sda_pin, GPIO_MODE_INPUT); local_i2c_delay();
}

static bool local_i2c_write_byte(uint8_t byte) {
    gpio_set_direction(s_sda_pin, GPIO_MODE_OUTPUT);
    for (int i = 0; i < 8; i++) {
        gpio_set_level(s_sda_pin, (byte & 0x80) ? 1 : 0); byte <<= 1; local_i2c_delay();
        gpio_set_level(s_scl_pin, 1); local_i2c_delay();
        gpio_set_level(s_scl_pin, 0); local_i2c_delay();
    }
    gpio_set_direction(s_sda_pin, GPIO_MODE_INPUT);
    gpio_set_level(s_scl_pin, 1); local_i2c_delay();
    bool ack = (gpio_get_level(s_sda_pin) == 0);
    gpio_set_level(s_scl_pin, 0); local_i2c_delay();
    return ack;
}

static uint8_t local_i2c_read_byte(bool ack) {
    uint8_t byte = 0;
    gpio_set_direction(s_sda_pin, GPIO_MODE_INPUT);
    for (int i = 0; i < 8; i++) {
        byte <<= 1;
        gpio_set_level(s_scl_pin, 1); local_i2c_delay();
        if (gpio_get_level(s_sda_pin)) byte |= 1;
        gpio_set_level(s_scl_pin, 0); local_i2c_delay();
    }
    gpio_set_direction(s_sda_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(s_sda_pin, ack ? 0 : 1);
    gpio_set_level(s_scl_pin, 1); local_i2c_delay();
    gpio_set_level(s_scl_pin, 0); local_i2c_delay();
    gpio_set_direction(s_sda_pin, GPIO_MODE_INPUT);  // 恢复 SDA 为输入/开漏
    return byte;
}

// ======================== I2C 寄存器操作 ========================

// 探测指定地址是否有设备应答
static bool i2c_probe(uint8_t dev_addr) {
    local_i2c_start();
    bool ack = local_i2c_write_byte((dev_addr << 1) | 0);
    local_i2c_stop();
    return ack;
}

// 向寄存器写入 1 字节
static void i2c_reg_write(uint8_t dev_addr, uint8_t reg, uint8_t val) {
    local_i2c_start();
    local_i2c_write_byte((dev_addr << 1) | 0);
    local_i2c_write_byte(reg);
    local_i2c_write_byte(val);
    local_i2c_stop();
}

// 从寄存器起始地址连续读取 len 字节（标准 I2C repeated-start 时序）
static void i2c_reg_read(uint8_t dev_addr, uint8_t reg, uint8_t *buf, int len) {
    // 第 1 步：写寄存器地址
    local_i2c_start();
    local_i2c_write_byte((dev_addr << 1) | 0);
    local_i2c_write_byte(reg);
    // 不 STOP，直接 RESTART
    local_i2c_start();
    local_i2c_write_byte((dev_addr << 1) | 1);
    // 第 2 步：连续读取，最后一个字节发 NACK
    for (int i = 0; i < len; i++) {
        buf[i] = local_i2c_read_byte(i < (len - 1));  // 最后字节 NACK
    }
    local_i2c_stop();
}

// ======================== 初始化和自动检测 ========================

esp_err_t msa311_init(int sda_io, int scl_io) {
    s_sda_pin = sda_io;
    s_scl_pin = scl_io;

    gpio_config_t io_conf = {
        .pin_bit_mask = ((1ULL << s_sda_pin) | (1ULL << s_scl_pin)),
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE
    };
    gpio_config(&io_conf);
    gpio_set_level(s_sda_pin, 1);
    gpio_set_level(s_scl_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    // 自动检测：先试 MSA311（0x62），再试 MSA301（0x26）
    if (i2c_probe(ADDR_MSA311)) {
        s_chip_type = CHIP_MSA311;
        ESP_LOGI(TAG, "Detected MSA311 @ 0x62");
    } else if (i2c_probe(ADDR_MSA301)) {
        s_chip_type = CHIP_MSA301;
        ESP_LOGI(TAG, "Detected MSA301 @ 0x26");
    } else {
        ESP_LOGE(TAG, "No MSA301/MSA311 found! Check wiring.");
        return ESP_FAIL;
    }

    // 唤醒芯片，进入普通工作模式（MSA301/MSA311 寄存器兼容）
    uint8_t addr = (s_chip_type == CHIP_MSA311) ? ADDR_MSA311 : ADDR_MSA301;
    i2c_reg_write(addr, REG_POWER_MODE, 0x00);
    vTaskDelay(pdMS_TO_TICKS(10));

    return ESP_OK;
}

// ======================== 读取加速度 ========================

void msa311_read_accel(float *x, float *y, float *z) {
    uint8_t addr = (s_chip_type == CHIP_MSA311) ? ADDR_MSA311 : ADDR_MSA301;

    // 一次性 burst 读取 6 字节，标准 I2C repeated-start 时序
    uint8_t abuf[6] = {0};
    i2c_reg_read(addr, REG_ACC_X_L, abuf, 6);

    // 拼合 16 位有符号值（小端序：低字节在前）
    int16_t raw_x = (int16_t)((abuf[1] << 8) | abuf[0]);
    int16_t raw_y = (int16_t)((abuf[3] << 8) | abuf[2]);
    int16_t raw_z = (int16_t)((abuf[5] << 8) | abuf[4]);

    // MSA301/MSA311 均为 12 位分辨率，右移 4 位去掉状态位
    // 默认 +/-2g 量程下灵敏度 = 1024 LSB/g
    *x = (float)(raw_x >> 4) / 1024.0f;
    *y = (float)(raw_y >> 4) / 1024.0f;
    *z = (float)(raw_z >> 4) / 1024.0f;
}

// ======================== MSA301 兼容探针 ========================

void test_only_msa301(float *x, float *y, float *z) {
    msa311_read_accel(x, y, z);
}

// MAX30102 占位（未实现）
void test_only_max30102(uint32_t *red, uint32_t *ir) {
    *red = 0;
    *ir = 0;
}