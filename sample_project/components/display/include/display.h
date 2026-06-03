#ifndef _DISPLAY_H_
#define _DISPLAY_H_

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// 初始化显示组件
esp_err_t display_init(void);

// 清屏
void display_clear(void);

// 核心绘制接口（中英文混写）
void display_draw_string(int x, int y, const char *str);

// 画线
void display_draw_line(int x0, int y0, int x1, int y1);

// 填充矩形
void display_draw_box(int x, int y, int w, int h);

#ifdef __cplusplus
}
#endif

#endif
