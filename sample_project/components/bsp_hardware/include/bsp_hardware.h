#pragma once
#include "esp_err.h"

#define BSP_SDA_1IO           21
#define BSP_SCL_1IO           22
#define BSP_IO_BUZZER         25
#define BSP_IO_IR_TX          26

typedef struct {
    int light_raw;       
    int mic_raw;         
    int ir_recv_raw;     
    uint8_t i2c_addr;    
    float accel_x;       
    float accel_y;       
    float accel_z;       
} bsp_sensor_t;

esp_err_t bsp_hardware_init(void);
void bsp_hardware_get_sensors(bsp_sensor_t *data);
void bsp_buzzer_set_tone(uint32_t freq_hz);
void bsp_ir_tx_burst(void);