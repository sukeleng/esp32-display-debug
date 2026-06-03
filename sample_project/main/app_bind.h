#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 获取当前绑定的身份
const char *app_bind_get_role(void);
int app_bind_get_uid(void);

// 进入绑定界面（阻塞式）
void app_bind_run(void);

#ifdef __cplusplus
}
#endif
