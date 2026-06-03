#include "max30102.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>

static const char *TAG = "max30102";

// ======================== MAX30102 寄存器定义 ========================
#define REG_INTR_STATUS_1   0x00
#define REG_INTR_STATUS_2   0x01
#define REG_INTR_ENABLE_1   0x02
#define REG_INTR_ENABLE_2   0x03
#define REG_FIFO_WR_PTR     0x04
#define REG_OVF_COUNTER     0x05
#define REG_FIFO_RD_PTR     0x06
#define REG_FIFO_DATA       0x07
#define REG_FIFO_CONFIG     0x08
#define REG_MODE_CONFIG     0x09
#define REG_SPO2_CONFIG     0x0A
#define REG_LED1_PA         0x0C
#define REG_LED2_PA         0x0D
#define REG_PILOT_PA        0x10
#define REG_MULTI_LED_CTRL1 0x11
#define REG_MULTI_LED_CTRL2 0x12
#define REG_TEMP_INTR       0x1F
#define REG_TEMP_FRAC       0x20
#define REG_TEMP_CONFIG     0x21
#define REG_PROX_INT_THRESH 0x30
#define REG_REV_ID          0xFE
#define REG_PART_ID         0xFF

// ======================== 静态变量 ========================
static i2c_port_t s_i2c_port = I2C_NUM_0;
static bool s_initialized = false;

// ======================== I2C 读写（旧版 API） ========================

static esp_err_t i2c_write_reg(uint8_t reg, uint8_t val) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MAX30102_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, val, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t i2c_read_reg(uint8_t reg, uint8_t *val) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MAX30102_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MAX30102_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, val, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t i2c_read_bytes(uint8_t reg, uint8_t *buf, int len) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MAX30102_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MAX30102_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    if (len > 1) {
        i2c_master_read(cmd, buf, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, buf + len - 1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

// ======================== 初始化 ========================

esp_err_t max30102_init(i2c_port_t port, gpio_num_t sda, gpio_num_t scl) {
    if (s_initialized) {
        ESP_LOGW(TAG, "Already initialized");
        return ESP_OK;
    }

    s_i2c_port = port;

    // 1. 配置并安装 I2C 驱动
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    ESP_ERROR_CHECK(i2c_param_config(port, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0));

    // 2. 自检：读 PART_ID
    uint8_t part_id = 0;
    esp_err_t err = i2c_read_reg(REG_PART_ID, &part_id);
    ESP_LOGI(TAG, "PART_ID = 0x%02X (expect 0x15), err=%d", part_id, err);
    if (err != ESP_OK || part_id != 0x15) {
        ESP_LOGE(TAG, "MAX30102 not found! PART_ID=0x%02X", part_id);
        i2c_driver_delete(port);
        return ESP_FAIL;
    }

    // 3. 软复位
    i2c_write_reg(REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(5));
    uint8_t val;
    int retry = 0;
    do {
        vTaskDelay(pdMS_TO_TICKS(2));
        i2c_read_reg(REG_MODE_CONFIG, &val);
    } while ((val & 0x40) && ++retry < 10);
    ESP_LOGI(TAG, "Reset done after %d retries", retry);

    // 4. 初始化寄存器
    i2c_write_reg(REG_INTR_ENABLE_1, 0xC0);
    i2c_write_reg(REG_INTR_ENABLE_2, 0x00);
    i2c_write_reg(REG_FIFO_WR_PTR, 0x00);
    i2c_write_reg(REG_OVF_COUNTER, 0x00);
    i2c_write_reg(REG_FIFO_RD_PTR, 0x00);
    i2c_write_reg(REG_FIFO_CONFIG, 0x4F);
    i2c_write_reg(REG_MODE_CONFIG, 0x03);
    i2c_write_reg(REG_SPO2_CONFIG, 0x27);
    i2c_write_reg(REG_LED1_PA, 0x24);
    i2c_write_reg(REG_LED2_PA, 0x24);
    i2c_write_reg(REG_PILOT_PA, 0x7F);
    vTaskDelay(pdMS_TO_TICKS(10));

    uint8_t mode;
    i2c_read_reg(REG_MODE_CONFIG, &mode);
    ESP_LOGI(TAG, "MODE_CONFIG = 0x%02X (expect 0x03)", mode);

    s_initialized = true;
    ESP_LOGI(TAG, "MAX30102 initialized on I2C port %d (SDA=%d, SCL=%d)", port, sda, scl);
    return ESP_OK;
}

void max30102_deinit(void) {
    if (s_initialized) {
        i2c_write_reg(REG_MODE_CONFIG, 0x80);  // 休眠
        esp_rom_delay_us(1000);
        i2c_driver_delete(s_i2c_port);
        s_initialized = false;
        ESP_LOGI(TAG, "Deinitialized");
    }
}

// ======================== 数据读取 ========================

bool max30102_read_sample(uint32_t *red, uint32_t *ir) {
    if (!s_initialized) return false;

    // 严格按 MicroPython 方式：读 INTR_STATUS(清标志) + 无条件读 FIFO
    uint8_t intr1, intr2;
    i2c_read_reg(REG_INTR_STATUS_1, &intr1);
    i2c_read_reg(REG_INTR_STATUS_2, &intr2);

    uint8_t buf[6];
    if (i2c_read_bytes(REG_FIFO_DATA, buf, 6) != ESP_OK) {
        return false;
    }

    // 过滤全零数据（FIFO 空时会读到 0）
    uint32_t r = ((uint32_t)buf[0] << 16) | ((uint32_t)buf[1] << 8) | buf[2];
    uint32_t i = ((uint32_t)buf[3] << 16) | ((uint32_t)buf[4] << 8) | buf[5];
    r &= 0x3FFFF;
    i &= 0x3FFFF;

    if (r == 0 && i == 0) return false;

    *red = r;
    *ir  = i;
    return true;
}

int max30102_read_samples(uint32_t *red_buf, uint32_t *ir_buf, int max_count) {
    int count = 0;
    for (int i = 0; i < max_count; i++) {
        if (max30102_read_sample(&red_buf[i], &ir_buf[i])) {
            count++;
        } else {
            break;
        }
    }
    return count;
}

uint8_t max30102_get_fifo_count(void) {
    if (!s_initialized) return 0;
    uint8_t wr_ptr, rd_ptr;
    i2c_read_reg(REG_FIFO_WR_PTR, &wr_ptr);
    i2c_read_reg(REG_FIFO_RD_PTR, &rd_ptr);
    return (wr_ptr >= rd_ptr) ? (wr_ptr - rd_ptr) : (32 + wr_ptr - rd_ptr);
}

// ======================== 温度读取 ========================

esp_err_t max30102_read_temp(float *temp_c) {
    if (!s_initialized) return ESP_FAIL;

    // 触发温度测量
    ESP_ERROR_CHECK(i2c_write_reg(REG_TEMP_CONFIG, 0x01));
    esp_rom_delay_us(30000);  // 等待 30ms

    uint8_t temp_int, temp_frac;
    ESP_ERROR_CHECK(i2c_read_reg(REG_TEMP_INTR, &temp_int));
    ESP_ERROR_CHECK(i2c_read_reg(REG_TEMP_FRAC, &temp_frac));

    *temp_c = (float)temp_int + (float)temp_frac * 0.0625f;
    return ESP_OK;
}

// ======================== 心率血氧算法 ========================
// 移植自 MicroPython 版本，保持算法一致性

#define SAMPLE_FREQ 100   // Hz
#define MA_SIZE     4     // 移动平均窗口

// 在数组中找峰值
static int find_peaks(const float *x, int size, float min_height,
                       int min_dist, int max_num, int *peak_locs) {
    int n_peaks = 0;
    int i = 1;
    while (i < size - 1 && n_peaks < max_num) {
        if (x[i] > min_height && x[i] > x[i - 1]) {
            int n_width = 1;
            while (i + n_width < size && x[i] == x[i + n_width]) {
                n_width++;
            }
            if (x[i] > x[i + n_width]) {
                peak_locs[n_peaks++] = i;
                i += n_width + 1;
            } else {
                i += n_width;
            }
        } else {
            i++;
        }
    }

    // 按高度排序
    int sorted[32] = {0};
    for (int j = 0; j < n_peaks; j++) sorted[j] = j;
    for (int j = 0; j < n_peaks - 1; j++) {
        for (int k = j + 1; k < n_peaks; k++) {
            if (x[peak_locs[sorted[j]]] < x[peak_locs[sorted[k]]]) {
                int tmp = sorted[j]; sorted[j] = sorted[k]; sorted[k] = tmp;
            }
        }
    }

    // 按最小距离过滤
    int filtered = 0;
    int result[32];
    for (int j = 0; j < n_peaks; j++) {
        int candidate = peak_locs[sorted[j]];
        bool ok = true;
        for (int k = 0; k < filtered; k++) {
            int dist = candidate - result[k];
            if (abs(dist) < min_dist) { ok = false; break; }
        }
        if (ok && filtered < max_num) {
            result[filtered++] = candidate;
        }
    }

    // 排序回原始顺序
    for (int j = 0; j < filtered - 1; j++) {
        for (int k = j + 1; k < filtered; k++) {
            if (result[j] > result[k]) {
                int tmp = result[j]; result[j] = result[k]; result[k] = tmp;
            }
        }
    }

    memcpy(peak_locs, result, filtered * sizeof(int));
    return filtered;
}

max30102_result_t max30102_calc_hr_spo2(const uint32_t *ir_buf,
                                         const uint32_t *red_buf,
                                         int buf_len) {
    max30102_result_t result = { .heart_rate = -1, .spo2 = -1,
                                  .hr_valid = false, .spo2_valid = false };

    if (buf_len < MA_SIZE + 2) return result;

    // 1. 计算 IR 均值，去直流
    float ir_mean = 0;
    for (int i = 0; i < buf_len; i++) ir_mean += (float)ir_buf[i];
    ir_mean /= buf_len;

    float x[MAX30102_BUF_SIZE];
    for (int i = 0; i < buf_len; i++) {
        x[i] = -((float)ir_buf[i] - ir_mean);
    }

    // 2. 移动平均平滑
    int m = buf_len - MA_SIZE;
    for (int i = 0; i < m; i++) {
        float sum = 0;
        for (int j = 0; j < MA_SIZE; j++) sum += x[i + j];
        x[i] = sum / MA_SIZE;
    }

    // 3. 计算阈值
    float n_th = 0;
    for (int i = 0; i < m; i++) n_th += x[i];
    n_th /= m;
    if (n_th < 30) n_th = 30;
    if (n_th > 60) n_th = 60;

    // 4. 找峰值（min_dist=30: 100Hz下约300ms，对应最大心率~200bpm）
    int peak_locs[32];
    int n_peaks = find_peaks(x, buf_len, n_th, 30, 15, peak_locs);

    // 5. 计算心率
    if (n_peaks >= 2) {
        float peak_sum = 0;
        for (int i = 1; i < n_peaks; i++) {
            peak_sum += (float)(peak_locs[i] - peak_locs[i - 1]);
        }
        float avg_interval = peak_sum / (n_peaks - 1);
        result.heart_rate = (int)((SAMPLE_FREQ * 60) / avg_interval);

        // 合法性校验：正常心率范围 30-220 bpm
        if (result.heart_rate >= 30 && result.heart_rate <= 220) {
            result.hr_valid = true;
        } else {
            result.heart_rate = -1;
        }
    }

    // 6. 计算 SpO2（比率法）
    float ratios[5];
    int ratio_cnt = 0;

    for (int k = 0; k < n_peaks - 1; k++) {
        if (peak_locs[k + 1] - peak_locs[k] <= 3) continue;

        // 找 DC 最大值（在两个谷之间）
        uint32_t red_dc_max = 0, ir_dc_max = 0;
        int red_dc_idx = peak_locs[k], ir_dc_idx = peak_locs[k];

        for (int i = peak_locs[k]; i <= peak_locs[k + 1]; i++) {
            if (red_buf[i] > red_dc_max) {
                red_dc_max = red_buf[i];
                red_dc_idx = i;
            }
            if (ir_buf[i] > ir_dc_max) {
                ir_dc_max = ir_buf[i];
                ir_dc_idx = i;
            }
        }

        // 计算 AC 分量（线性插值）
        float red_ac = (float)(red_buf[peak_locs[k + 1]] - red_buf[peak_locs[k]])
                     * (red_dc_idx - peak_locs[k])
                     / (peak_locs[k + 1] - peak_locs[k]);
        red_ac = (float)red_buf[peak_locs[k]] + red_ac;
        red_ac = (float)red_buf[red_dc_idx] - red_ac;

        float ir_ac = (float)(ir_buf[peak_locs[k + 1]] - ir_buf[peak_locs[k]])
                    * (ir_dc_idx - peak_locs[k])
                    / (peak_locs[k + 1] - peak_locs[k]);
        ir_ac = (float)ir_buf[peak_locs[k]] + ir_ac;
        ir_ac = (float)ir_buf[ir_dc_idx] - ir_ac;

        if (ir_ac > 0 && red_ac > 0 && ratio_cnt < 5) {
            float ratio = (red_ac * ir_dc_max) / (ir_ac * red_dc_max) * 100.0f;
            ratios[ratio_cnt++] = ratio;
        }
    }

    // 排序取中位数
    if (ratio_cnt > 0) {
        for (int i = 0; i < ratio_cnt - 1; i++) {
            for (int j = i + 1; j < ratio_cnt; j++) {
                if (ratios[i] > ratios[j]) {
                    float tmp = ratios[i]; ratios[i] = ratios[j]; ratios[j] = tmp;
                }
            }
        }
        float ratio_ave = ratios[ratio_cnt / 2];

        if (ratio_ave > 2 && ratio_ave < 184) {
            // 多项式拟合: SpO2 = -45.06*R^2 + 30.354*R + 94.845
            result.spo2 = (int)((-45.06f * ratio_ave * ratio_ave / 10000.0f)
                               + (30.054f * ratio_ave / 100.0f) + 94.845f);
            result.spo2_valid = true;
        }
    }

    return result;
}
