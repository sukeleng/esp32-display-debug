#ifndef NETWORK_H
#define NETWORK_H

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { QUIZ_NONE, QUIZ_CHOICE, QUIZ_TF, QUIZ_NUM } quiz_type_t;

esp_err_t network_init(void);
bool network_poll(void);
quiz_type_t network_get_quiz_type(void);
bool network_is_quiz_forced(void);
void network_send_ack(const char *role, int uid);
void network_send_answer(const char *ans, const char *role, int uid);
const char *network_get_teacher_ip(void);
bool network_is_connected(void);

#ifdef __cplusplus
}
#endif

#endif // NETWORK_H