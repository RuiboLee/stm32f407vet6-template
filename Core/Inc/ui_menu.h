#ifndef UI_MENU_H
#define UI_MENU_H

#include "ui_engine.h"
#include <stdint.h>

typedef struct {
    const char *text;
    void (*action)(void);
} ui_menu_item_t;

typedef struct {
    ui_scene_t base;           /* "inherits" ui_scene_t */
    const char *title;
    const ui_menu_item_t *items;
    uint8_t item_count;
    uint8_t selection;
    uint8_t scroll_offset;
} ui_menu_t;

void ui_menu_init(ui_menu_t *menu, const char *title,
                  const ui_menu_item_t *items, uint8_t count);
void ui_menu_up(ui_menu_t *menu);
void ui_menu_down(ui_menu_t *menu);
void ui_menu_select(ui_menu_t *menu);

#endif
