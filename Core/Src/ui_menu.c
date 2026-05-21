#include "ui_menu.h"
#include "ssd1306.h"
#include <string.h>

#define ITEM_Y_START  11
#define ITEM_HEIGHT   10
#define MAX_VISIBLE   5

/* ── scene callbacks (static, assigned in init) ────────── */

static void menu_enter(ui_scene_t *self)
{
    (void)self;
}

static void menu_exit(ui_scene_t *self)
{
    (void)self;
}

static void menu_draw(ui_scene_t *self)
{
    ui_menu_t *m = (ui_menu_t *)self;
    uint8_t y;

    /* title */
    ssd1306_DrawString(0, 0, m->title, 1);
    ssd1306_DrawLine(0, 9, SSD1306_WIDTH - 1, 9, 1);

    /* items */
    for (uint8_t i = 0; i < m->item_count && i < m->scroll_offset + MAX_VISIBLE; i++) {
        if (i < m->scroll_offset) continue;

        y = ITEM_Y_START + (i - m->scroll_offset) * ITEM_HEIGHT;
        if (y + 8 > SSD1306_HEIGHT) break;

        if (i == m->selection) {
            /* highlighted selection */
            ssd1306_DrawRect(0, y - 1, SSD1306_WIDTH, 9, 1);
            ssd1306_DrawString(4, y, m->items[i].text, 1);
        } else {
            ssd1306_DrawString(4, y, m->items[i].text, 1);
        }
    }
}

/* ── public API ────────────────────────────────────────── */

void ui_menu_init(ui_menu_t *menu, const char *title,
                  const ui_menu_item_t *items, uint8_t count)
{
    menu->base.enter = menu_enter;
    menu->base.exit  = menu_exit;
    menu->base.draw  = menu_draw;
    menu->title      = title;
    menu->items      = items;
    menu->item_count = count;
    menu->selection  = 0;
    menu->scroll_offset = 0;
}

void ui_menu_up(ui_menu_t *menu)
{
    if (menu->selection == 0) return;
    menu->selection--;
    if (menu->selection < menu->scroll_offset) {
        menu->scroll_offset = menu->selection;
    }
}

void ui_menu_down(ui_menu_t *menu)
{
    if (menu->item_count == 0 || menu->selection >= menu->item_count - 1) return;
    menu->selection++;
    if (menu->selection >= menu->scroll_offset + MAX_VISIBLE) {
        menu->scroll_offset = menu->selection - MAX_VISIBLE + 1;
    }
}

void ui_menu_select(ui_menu_t *menu)
{
    if (menu->item_count == 0) return;
    if (menu->items[menu->selection].action) {
        menu->items[menu->selection].action();
    }
}
