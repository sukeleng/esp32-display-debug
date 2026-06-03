#pragma once
#include "app_state.h"
#include "buttons.h"

#ifdef __cplusplus
extern "C" {
#endif

// 获取/设置当前应用状态
app_state_t app_menu_get_state(void);
void app_menu_set_state(app_state_t s);

// 渲染菜单界面
void app_menu_render(void);

// 处理菜单状态下的按键（上下导航）
void app_menu_handle_button(button_id_t btn);

// 获取当前菜单选中项索引
int app_menu_get_selection(void);

#ifdef __cplusplus
}
#endif
