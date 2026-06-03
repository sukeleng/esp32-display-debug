#include "app_menu.h"
#include "app_state.h"
#include "display.h"
#include <stdio.h>

#define MENU_COUNT 4

static app_state_t s_state = STATE_MENU;
static int s_menu_idx = 0;

// 菜单项 — UTF-8 中文
static const char *s_menu_items[MENU_COUNT] = {
    "1. Gravity Ball",
    "2. Heart/SpO2",
    "3. Quiz System",
    "4. Bind ID"
};

app_state_t app_menu_get_state(void) { return s_state; }
void app_menu_set_state(app_state_t s) { s_state = s; }

void app_menu_render(void) {
    display_clear();
    display_draw_string(30, 0, "Select Mode");

    int start = (s_menu_idx < 3) ? 0 : s_menu_idx - 2;
    for (int i = 0; i < 4 && (start + i) < MENU_COUNT; i++) {
        char buf[48];
        snprintf(buf, sizeof(buf), "%s %s",
                 ((start + i) == s_menu_idx) ? ">" : " ",
                 s_menu_items[start + i]);
        display_draw_string(12, 16 + i * 12, buf);
    }

    display_draw_string(34, 54, "OK=Enter");
}

void app_menu_handle_button(button_id_t btn) {
    if (btn == BUTTON_UP) {
        s_menu_idx = (s_menu_idx > 0) ? (s_menu_idx - 1) : (MENU_COUNT - 1);
        app_menu_render();
    } else if (btn == BUTTON_DOWN) {
        s_menu_idx = (s_menu_idx < MENU_COUNT - 1) ? (s_menu_idx + 1) : 0;
        app_menu_render();
    }
}

int app_menu_get_selection(void) { return s_menu_idx; }
