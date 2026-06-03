#pragma once
#include "esp_err.h"
#include <stdint.h>

esp_err_t msa311_init(int sda_io, int scl_io);
void msa311_read_accel(float *x, float *y, float *z);

// 专属新增两路独立探针接口
void test_only_msa301(float *x, float *y, float *z);
void test_only_max30102(uint32_t *red, uint32_t *ir);