#include "ui_engine.h"
#include "ssd1306.h"
#include <string.h>

static ui_scene_t *current_scene;
static ui_scene_t *next_scene;
static ui_transition_t active_transition;
static uint8_t  trans_frame;       /* 0 .. total_frames */
static uint8_t  trans_total;
static uint8_t  old_fb[SSD1306_BUFFER_SIZE];

/* ── helpers ───────────────────────────────────────────── */

static uint8_t trans_frame_count(ui_transition_t t)
{
    switch (t) {
    case UI_TRANS_SLIDE_LEFT:
    case UI_TRANS_SLIDE_RIGHT:
    case UI_TRANS_SLIDE_UP:
    case UI_TRANS_SLIDE_DOWN:
        return UI_TRANS_SLIDE_FRAMES;
    case UI_TRANS_WIPE_LEFT:
    case UI_TRANS_WIPE_RIGHT:
        return UI_TRANS_WIPE_FRAMES;
    case UI_TRANS_FADE:
        return UI_TRANS_FADE_FRAMES;
    default:
        return 0;
    }
}

/* Copy old_fb pixels to framebuffer at (ox, oy) offset.
   Pixels that fall outside the screen are clipped. */
static void blit_old_fb(int16_t ox, int16_t oy)
{
    for (uint8_t y = 0; y < SSD1306_HEIGHT; y++) {
        for (uint8_t x = 0; x < SSD1306_WIDTH; x++) {
            if (old_fb[x + (y / 8) * SSD1306_WIDTH] & (1 << (y & 7))) {
                int16_t dx = (int16_t)x + ox;
                int16_t dy = (int16_t)y + oy;
                if (dx >= 0 && dx < SSD1306_WIDTH &&
                    dy >= 0 && dy < SSD1306_HEIGHT) {
                    ssd1306_DrawPixel((uint8_t)dx, (uint8_t)dy, 1);
                }
            }
        }
    }
}

/* Copy old_fb pixels in a specific column range [col_start, col_end) */
static void blit_old_fb_cols(uint8_t col_start, uint8_t col_end)
{
    if (col_start >= col_end) return;
    for (uint8_t c = col_start; c < col_end && c < SSD1306_WIDTH; c++) {
        for (uint8_t p = 0; p < 8; p++) {
            uint8_t byte = old_fb[c + p * SSD1306_WIDTH];
            if (byte) {
                for (uint8_t b = 0; b < 8; b++) {
                    if (byte & (1 << b)) {
                        ssd1306_DrawPixel(c, p * 8 + b, 1);
                    }
                }
            }
        }
    }
}

/* ── slide transitions ─────────────────────────────────── */

static void trans_slide_h(int16_t ox)
{
    ssd1306_Fill(0);
    next_scene->draw(next_scene);
    blit_old_fb(ox, 0);
}

static void trans_slide_v(int16_t oy)
{
    ssd1306_Fill(0);
    next_scene->draw(next_scene);
    blit_old_fb(0, oy);
}

/* ── wipe transitions ──────────────────────────────────── */

static void trans_wipe_left(void)
{
    uint8_t reveal = (uint8_t)((uint32_t)trans_frame * SSD1306_WIDTH / UI_TRANS_WIPE_FRAMES);
    ssd1306_Fill(0);
    next_scene->draw(next_scene);
    blit_old_fb_cols(reveal, SSD1306_WIDTH);
}

static void trans_wipe_right(void)
{
    uint8_t reveal = (uint8_t)((uint32_t)trans_frame * SSD1306_WIDTH / UI_TRANS_WIPE_FRAMES);
    uint8_t hide_end = SSD1306_WIDTH - reveal;
    ssd1306_Fill(0);
    next_scene->draw(next_scene);
    blit_old_fb_cols(0, hide_end);
}

/* ── fade transition ───────────────────────────────────── */

static void trans_fade(void)
{
    uint8_t half = UI_TRANS_FADE_FRAMES / 2;
    if (trans_frame < half) {
        /* fade-out: show old scene */
        memcpy(ssd1306_GetFramebuffer(), old_fb, SSD1306_BUFFER_SIZE);
    } else if (trans_frame == half) {
        /* black frame */
        ssd1306_Fill(0);
    } else {
        /* fade-in: show new scene */
        ssd1306_Fill(0);
        next_scene->draw(next_scene);
    }
}

/* ── public API ────────────────────────────────────────── */

void ui_engine_init(ui_scene_t *start_scene)
{
    current_scene = start_scene;
    next_scene = NULL;
    active_transition = UI_TRANS_NONE;
    trans_frame = 0;
    trans_total = 0;

    if (current_scene && current_scene->enter) {
        current_scene->enter(current_scene);
    }
}

void ui_engine_update(void)
{
    if (active_transition == UI_TRANS_NONE) {
        /* idle: just draw current scene */
        if (current_scene && current_scene->draw) {
            ssd1306_Fill(0);
            current_scene->draw(current_scene);
        }
        ssd1306_UpdateScreen();
        return;
    }

    /* ── transition in progress ─────────────────────── */
    if (trans_frame >= trans_total) {
        /* transition complete */
        if (current_scene && current_scene->exit) {
            current_scene->exit(current_scene);
        }
        current_scene = next_scene;
        next_scene = NULL;
        active_transition = UI_TRANS_NONE;

        if (current_scene && current_scene->enter) {
            current_scene->enter(current_scene);
        }

        /* draw final frame */
        ssd1306_Fill(0);
        if (current_scene && current_scene->draw) {
            current_scene->draw(current_scene);
        }
        ssd1306_UpdateScreen();
        return;
    }

    /* render transition frame */
    switch (active_transition) {
    case UI_TRANS_SLIDE_LEFT: {
        int16_t ox = -(int16_t)((uint32_t)trans_frame * SSD1306_WIDTH / UI_TRANS_SLIDE_FRAMES);
        trans_slide_h(ox);
        break;
    }
    case UI_TRANS_SLIDE_RIGHT: {
        int16_t ox = (int16_t)((uint32_t)trans_frame * SSD1306_WIDTH / UI_TRANS_SLIDE_FRAMES);
        trans_slide_h(ox);
        break;
    }
    case UI_TRANS_SLIDE_UP: {
        int16_t oy = -(int16_t)((uint32_t)trans_frame * SSD1306_HEIGHT / UI_TRANS_SLIDE_FRAMES);
        trans_slide_v(oy);
        break;
    }
    case UI_TRANS_SLIDE_DOWN: {
        int16_t oy = (int16_t)((uint32_t)trans_frame * SSD1306_HEIGHT / UI_TRANS_SLIDE_FRAMES);
        trans_slide_v(oy);
        break;
    }
    case UI_TRANS_WIPE_LEFT:
        trans_wipe_left();
        break;
    case UI_TRANS_WIPE_RIGHT:
        trans_wipe_right();
        break;
    case UI_TRANS_FADE:
        trans_fade();
        break;
    default:
        break;
    }

    ssd1306_UpdateScreen();
    trans_frame++;
}

void ui_engine_switch(ui_scene_t *next, ui_transition_t trans)
{
    if (ui_engine_in_transition()) return;

    next_scene = next;
    active_transition = trans;
    trans_total = trans_frame_count(trans);
    trans_frame = 0;

    if (trans != UI_TRANS_NONE) {
        /* snapshot current framebuffer for transition compositing */
        memcpy(old_fb, ssd1306_GetFramebuffer(), SSD1306_BUFFER_SIZE);
    }
}

int ui_engine_in_transition(void)
{
    return active_transition != UI_TRANS_NONE;
}

ui_scene_t *ui_engine_current_scene(void)
{
    return current_scene;
}
