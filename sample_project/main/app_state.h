#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 全局应用状态枚举（独立文件，避免循环依赖）
typedef enum {
    STATE_MENU,
    STATE_GRAVITY_BALL,
    STATE_BLOOD_OXYGEN,
    STATE_QUIZ,
    STATE_BIND
} app_state_t;

#ifdef __cplusplus
}
#endif
