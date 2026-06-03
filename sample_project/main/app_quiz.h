#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

void app_quiz_enter(const char *role, int uid);
bool app_quiz_is_active(void);
void app_quiz_exit(void);
void app_quiz_run(QueueHandle_t btn_q, const char *role, int uid);

#ifdef __cplusplus
}
#endif
