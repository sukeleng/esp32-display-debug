#include "bsp_hardware.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"

static adc_oneshot_unit_handle_t s_adc_handle = NULL;

esp_err_t bsp_hardware_init(void) {
    // 1. 初始化 ADC1 模拟采样通道
    adc_oneshot_unit_init_cfg_t adc_init_cfg = { .unit_id = ADC_UNIT_1, .clk_src = ADC_DIGI_CLK_SRC_DEFAULT };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&adc_init_cfg, &s_adc_handle));
    adc_oneshot_chan_cfg_t adc_ch_cfg = { .bitwidth = ADC_BITWIDTH_12, .atten = ADC_ATTEN_DB_12 };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc_handle, ADC_CHANNEL_0, &adc_ch_cfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc_handle, ADC_CHANNEL_3, &adc_ch_cfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc_handle, ADC_CHANNEL_5, &adc_ch_cfg));

    // 2. 初始化蜂鸣器 (LEDC)
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0, .freq_hz = 2000, .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
    ledc_channel_config_t ledc_ch = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0, .gpio_num = BSP_IO_BUZZER, .duty = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_ch));

    // 3. 初始化红外发射 38kHz 调制器
    ledc_timer_config_t ir_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_1, .freq_hz = 38000, .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ir_timer));
    ledc_channel_config_t ir_ch = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_1,
        .timer_sel = LEDC_TIMER_1, .gpio_num = BSP_IO_IR_TX, .duty = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ir_ch));

    return ESP_OK;
}

void bsp_hardware_get_sensors(bsp_sensor_t *data) {
    if (!data) return;
    adc_oneshot_read(s_adc_handle, ADC_CHANNEL_0, &data->light_raw);     
    adc_oneshot_read(s_adc_handle, ADC_CHANNEL_3, &data->mic_raw);       
    adc_oneshot_read(s_adc_handle, ADC_CHANNEL_5, &data->ir_recv_raw);   
    
    // 大管家不再管 I2C 地址，把这部分权力移交给独立组件和 main.c
    data->i2c_addr = 0x26; 
}

void bsp_buzzer_set_tone(uint32_t freq_hz) {
    if (freq_hz == 0) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    } else {
        ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, freq_hz);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 512); 
    }
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void bsp_ir_tx_burst(void) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 128);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
    vTaskDelay(pdMS_TO_TICKS(50)); 
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
}