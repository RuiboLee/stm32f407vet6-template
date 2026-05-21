#ifndef UI_ENGINE_H
#define UI_ENGINE_H

#include <stdint.h>

/* ── forward declarations ──────────────────────────────── */
typedef struct ui_scene ui_scene_t;

/* ── scene (abstract interface) ────────────────────────── */
struct ui_scene {
    void (*enter)(ui_scene_t *self);
    void (*exit)(ui_scene_t *self);
    void (*draw)(ui_scene_t *self);
};

/* ── transition types ──────────────────────────────────── */
typedef enum {
    UI_TRANS_NONE,
    UI_TRANS_SLIDE_LEFT,
    UI_TRANS_SLIDE_RIGHT,
    UI_TRANS_SLIDE_UP,
    UI_TRANS_SLIDE_DOWN,
    UI_TRANS_WIPE_LEFT,
    UI_TRANS_WIPE_RIGHT,
    UI_TRANS_FADE,
    UI_TRANS_COUNT,
} ui_transition_t;

/* ── transition config ─────────────────────────────────── */
#define UI_TRANS_SLIDE_FRAMES  14
#define UI_TRANS_WIPE_FRAMES   10
#define UI_TRANS_FADE_FRAMES   8

/* ── engine API ────────────────────────────────────────── */
void ui_engine_init(ui_scene_t *start_scene);
void ui_engine_update(void);
void ui_engine_switch(ui_scene_t *next, ui_transition_t trans);
int  ui_engine_in_transition(void);
ui_scene_t *ui_engine_current_scene(void);

#endif
