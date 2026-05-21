#include "main.h"
#include "app_config.h"
#include "key_input.h"
#include "ssd1306.h"
#include "ui_engine.h"
#include "ui_menu.h"
#include <stdio.h>
#include <string.h>

#define LED_GPIO_PORT GPIOB
#define LED_PIN       GPIO_PIN_2
#define ENABLE_AUTO_DEMO 0

I2C_HandleTypeDef hi2c1;
TIM_HandleTypeDef htim6;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM6_Init(void);
static void app_handle_key_events(uint32_t events);
static void settings_handle_key_events(uint32_t events);

/* ══════════════════════════════════════════════════════════
   Scene 1: Particles
   ══════════════════════════════════════════════════════════ */

typedef struct {
    ui_scene_t base;
    int32_t x, y, vx, vy;
} particle_t;

typedef struct {
    ui_scene_t base;
    particle_t particles[6];
    uint32_t last_tick;
    uint32_t frame_count;
    uint32_t fps;
    char fps_buf[12];
} particles_scene_t;

static void particles_enter(ui_scene_t *self)
{
    particles_scene_t *ps = (particles_scene_t *)self;

    particle_t init[6] = {
        { {NULL,NULL,NULL},  10 << 16,  10 << 16,   8000,  11000 },
        { {NULL,NULL,NULL}, 100 << 16,  20 << 16, -11000,   7000 },
        { {NULL,NULL,NULL},  30 << 16,  50 << 16,  13000,  -9000 },
        { {NULL,NULL,NULL},  80 << 16,  15 << 16,  -7000,  12000 },
        { {NULL,NULL,NULL},  50 << 16,  40 << 16,   9000, -11000 },
        { {NULL,NULL,NULL}, 110 << 16,  55 << 16, -10000,  -8000 },
    };
    uint16_t speed = app_config_get()->particle_speed_percent;

    for (uint8_t i = 0; i < 6; i++) {
        init[i].vx = (init[i].vx * speed) / 100;
        init[i].vy = (init[i].vy * speed) / 100;
    }

    memcpy(ps->particles, init, sizeof(init));
    ps->last_tick = HAL_GetTick();
    ps->frame_count = 0;
    ps->fps = 0;
}

static void particles_exit(ui_scene_t *self)
{
    (void)self;
}

static void particles_draw(ui_scene_t *self)
{
    particles_scene_t *ps = (particles_scene_t *)self;

    for (int i = 0; i < 6; i++) {
        ps->particles[i].x += ps->particles[i].vx;
        ps->particles[i].y += ps->particles[i].vy;

        if (ps->particles[i].x <= 0) {
            ps->particles[i].x = 0;
            ps->particles[i].vx = -ps->particles[i].vx;
        }
        if (ps->particles[i].x >= 127 << 16) {
            ps->particles[i].x = 127 << 16;
            ps->particles[i].vx = -ps->particles[i].vx;
        }
        if (ps->particles[i].y <= 0) {
            ps->particles[i].y = 0;
            ps->particles[i].vy = -ps->particles[i].vy;
        }
        if (ps->particles[i].y >= 63 << 16) {
            ps->particles[i].y = 63 << 16;
            ps->particles[i].vy = -ps->particles[i].vy;
        }

        int px = ps->particles[i].x >> 16;
        int py = ps->particles[i].y >> 16;

        ssd1306_DrawPixel(px,     py,     1);
        ssd1306_DrawPixel(px + 1, py,     1);
        ssd1306_DrawPixel(px,     py + 1, 1);
        ssd1306_DrawPixel(px + 1, py + 1, 1);
    }

    ps->frame_count++;
    if (HAL_GetTick() - ps->last_tick >= 1000) {
        ps->fps = ps->frame_count;
        ps->frame_count = 0;
        ps->last_tick = HAL_GetTick();
    }
    snprintf(ps->fps_buf, sizeof(ps->fps_buf), "FPS:%lu", ps->fps);
    ssd1306_DrawString(0, 0, ps->fps_buf, 1);
}

static particles_scene_t particles_scene;

static void particles_scene_init(void)
{
    particles_scene.base.enter = particles_enter;
    particles_scene.base.exit  = particles_exit;
    particles_scene.base.draw  = particles_draw;
    particles_enter(&particles_scene.base);
}

typedef struct {
    int16_t x;
    int16_t y;
    int16_t z;
} cube_vec3_t;

typedef struct {
    int16_t x;
    int16_t y;
} cube_vec2_t;

typedef struct {
    ui_scene_t base;
    uint32_t start_tick;
} cube_scene_t;

static const cube_vec3_t cube_vertices[8] = {
    { -16, -16, -16 },
    {  16, -16, -16 },
    {  16,  16, -16 },
    { -16,  16, -16 },
    { -16, -16,  16 },
    {  16, -16,  16 },
    {  16,  16,  16 },
    { -16,  16,  16 },
};

static const uint8_t cube_edges[12][2] = {
    { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
    { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
    { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
};

static const int16_t cube_sin_table[91] = {
      0,   4,   9,  13,  18,  22,  27,  31,  36,  40,  44,  49,  53,
     58,  62,  66,  71,  75,  79,  83,  88,  92,  96, 100, 104, 108,
    112, 116, 120, 124, 128, 132, 136, 139, 143, 147, 150, 154, 158,
    161, 165, 168, 171, 175, 178, 181, 184, 187, 190, 193, 196, 199,
    202, 204, 207, 210, 212, 215, 217, 219, 222, 224, 226, 228, 230,
    232, 234, 236, 237, 239, 241, 242, 243, 245, 246, 247, 248, 249,
    250, 251, 252, 253, 254, 254, 255, 255, 255, 256, 256, 256, 256
};

static int16_t cube_sin_deg(int16_t deg)
{
    while (deg < 0) {
        deg += 360;
    }
    deg %= 360;

    if (deg <= 90) {
        return cube_sin_table[deg];
    }
    if (deg <= 180) {
        return cube_sin_table[180 - deg];
    }
    if (deg <= 270) {
        return -cube_sin_table[deg - 180];
    }
    return -cube_sin_table[360 - deg];
}

static int16_t cube_cos_deg(int16_t deg)
{
    return cube_sin_deg(deg + 90);
}

static cube_vec3_t cube_rotate(cube_vec3_t p, int16_t ax, int16_t ay, int16_t az)
{
    int32_t x = p.x;
    int32_t y = p.y;
    int32_t z = p.z;
    int16_t s = cube_sin_deg(ax);
    int16_t c = cube_cos_deg(ax);
    int32_t ty = (y * c - z * s) >> 8;
    int32_t tz = (y * s + z * c) >> 8;

    y = ty;
    z = tz;
    s = cube_sin_deg(ay);
    c = cube_cos_deg(ay);
    int32_t tx = (x * c + z * s) >> 8;
    tz = (-x * s + z * c) >> 8;

    x = tx;
    z = tz;
    s = cube_sin_deg(az);
    c = cube_cos_deg(az);
    tx = (x * c - y * s) >> 8;
    ty = (x * s + y * c) >> 8;

    cube_vec3_t result = { (int16_t)tx, (int16_t)ty, (int16_t)z };
    return result;
}

static cube_vec2_t cube_project(cube_vec3_t p)
{
    int16_t z = p.z + 96;
    cube_vec2_t result = {
        (int16_t)(64 + ((int32_t)p.x * 72) / z),
        (int16_t)(32 + ((int32_t)p.y * 72) / z),
    };
    return result;
}

static void cube_enter(ui_scene_t *self)
{
    cube_scene_t *cs = (cube_scene_t *)self;
    cs->start_tick = HAL_GetTick();
}

static void cube_exit(ui_scene_t *self)
{
    (void)self;
}

static void cube_draw(ui_scene_t *self)
{
    cube_scene_t *cs = (cube_scene_t *)self;
    uint32_t elapsed = HAL_GetTick() - cs->start_tick;
    uint16_t speed = app_config_get()->cube_speed_percent;
    uint32_t dx = (35u * 100u) / speed;
    uint32_t dy = (27u * 100u) / speed;
    uint32_t dz = (51u * 100u) / speed;
    int16_t ax = (elapsed / dx) % 360;
    int16_t ay = (elapsed / dy) % 360;
    int16_t az = (elapsed / dz) % 360;
    cube_vec2_t projected[8];

    for (uint8_t i = 0; i < 8; i++) {
        projected[i] = cube_project(cube_rotate(cube_vertices[i], ax, ay, az));
    }

    for (uint8_t i = 0; i < 12; i++) {
        cube_vec2_t a = projected[cube_edges[i][0]];
        cube_vec2_t b = projected[cube_edges[i][1]];

        if (a.x >= 0 && a.x < SSD1306_WIDTH && a.y >= 0 && a.y < SSD1306_HEIGHT &&
            b.x >= 0 && b.x < SSD1306_WIDTH && b.y >= 0 && b.y < SSD1306_HEIGHT) {
            ssd1306_DrawLine((uint8_t)a.x, (uint8_t)a.y,
                             (uint8_t)b.x, (uint8_t)b.y, 1);
        }
    }
}

static cube_scene_t cube_scene;

static void cube_scene_init(void)
{
    cube_scene.base.enter = cube_enter;
    cube_scene.base.exit  = cube_exit;
    cube_scene.base.draw  = cube_draw;
    cube_enter(&cube_scene.base);
}

/* ══════════════════════════════════════════════════════════
   Scene 2: About
   ══════════════════════════════════════════════════════════ */

static void about_enter(ui_scene_t *self) { (void)self; }
static void about_exit(ui_scene_t *self)  { (void)self; }

static void about_draw(ui_scene_t *self)
{
    (void)self;
    ssd1306_DrawString(0, 0,  "STM32F407VET6", 1);
    ssd1306_DrawLine(0, 10, 127, 10, 1);
    ssd1306_DrawString(0, 14, "SSD1306 OLED", 1);
    ssd1306_DrawString(0, 24, "128x64 I2C", 1);
    ssd1306_DrawString(0, 34, "Menu Framework", 1);
    ssd1306_DrawString(0, 44, "w/ Transitions", 1);
    ssd1306_DrawString(0, 56, "F407 168MHz", 1);
}

static ui_scene_t about_scene = { about_enter, about_exit, about_draw };
static ui_menu_t main_menu;

typedef struct {
    ui_scene_t base;
    uint8_t selection;
    uint8_t editing;
    app_config_t draft;
    uint32_t message_until;
    char message[16];
} settings_scene_t;

static settings_scene_t settings_scene;

static void settings_load_draft(void)
{
    settings_scene.draft = *app_config_get();
    settings_scene.selection = 0;
    settings_scene.editing = 0;
    settings_scene.message_until = 0;
    settings_scene.message[0] = '\0';
}

static void settings_enter(ui_scene_t *self)
{
    (void)self;
    settings_load_draft();
}

static void settings_exit(ui_scene_t *self)
{
    (void)self;
}

static void settings_draw_row(uint8_t row, const char *text)
{
    uint8_t y = 14 + row * 10;
    ssd1306_DrawString(0, y, text, 1);
}

static void settings_draw(ui_scene_t *self)
{
    settings_scene_t *settings = (settings_scene_t *)self;
    char line[20];
    char marker;

    ssd1306_DrawString(0, 0, "Settings", 1);
    ssd1306_DrawLine(0, 10, 127, 10, 1);

    marker = settings->selection == 0 ? (settings->editing ? '*' : '>') : ' ';
    snprintf(line, sizeof(line), "%c Cube:%u%%", marker, settings->draft.cube_speed_percent);
    settings_draw_row(0, line);

    marker = settings->selection == 1 ? (settings->editing ? '*' : '>') : ' ';
    snprintf(line, sizeof(line), "%c Part:%u%%", marker, settings->draft.particle_speed_percent);
    settings_draw_row(1, line);

    snprintf(line, sizeof(line), "%c Save&Back", settings->selection == 2 ? '>' : ' ');
    settings_draw_row(2, line);

    snprintf(line, sizeof(line), "%c Cancel", settings->selection == 3 ? '>' : ' ');
    settings_draw_row(3, line);

    if (settings->message_until && HAL_GetTick() < settings->message_until) {
        ssd1306_DrawString(0, 56, settings->message, 1);
    }
}

static void settings_scene_init(void)
{
    settings_scene.base.enter = settings_enter;
    settings_scene.base.exit = settings_exit;
    settings_scene.base.draw = settings_draw;
    settings_load_draft();
}

static void settings_adjust_selected(int16_t delta)
{
    uint16_t *value = settings_scene.selection == 0 ?
        &settings_scene.draft.cube_speed_percent :
        &settings_scene.draft.particle_speed_percent;
    int16_t next = (int16_t)*value + delta;

    if (next < APP_CONFIG_SPEED_MIN) {
        next = APP_CONFIG_SPEED_MIN;
    }
    if (next > APP_CONFIG_SPEED_MAX) {
        next = APP_CONFIG_SPEED_MAX;
    }

    *value = (uint16_t)next;
}

static void settings_return_to_menu(void)
{
    ui_engine_switch(&main_menu.base, UI_TRANS_SLIDE_RIGHT);
}

static void settings_save_and_back(void)
{
    app_config_t *config = app_config_mutable();
    app_config_t old_config = *config;

    *config = settings_scene.draft;
    app_config_clamp(config);

    if (app_config_save() == 0) {
        settings_return_to_menu();
    } else {
        *config = old_config;
        snprintf(settings_scene.message, sizeof(settings_scene.message), "Save Failed");
        settings_scene.message_until = HAL_GetTick() + 1500;
    }
}

static void settings_handle_key_events(uint32_t events)
{
    if (events & KEY_EVENT_SHARP_LONG) {
        settings_return_to_menu();
        return;
    }

    if (settings_scene.editing) {
        if (events & KEY_EVENT_UP_SHORT) {
            settings_adjust_selected(APP_CONFIG_SPEED_STEP);
        }
        if (events & KEY_EVENT_DOWN_SHORT) {
            settings_adjust_selected(-APP_CONFIG_SPEED_STEP);
        }
        if (events & KEY_EVENT_SHARP_SHORT) {
            settings_scene.editing = 0;
        }
        return;
    }

    if (events & KEY_EVENT_UP_SHORT) {
        if (settings_scene.selection > 0) {
            settings_scene.selection--;
        }
    }
    if (events & KEY_EVENT_DOWN_SHORT) {
        if (settings_scene.selection < 3) {
            settings_scene.selection++;
        }
    }
    if (events & KEY_EVENT_SHARP_SHORT) {
        if (settings_scene.selection < 2) {
            settings_scene.editing = 1;
        } else if (settings_scene.selection == 2) {
            settings_save_and_back();
        } else {
            settings_return_to_menu();
        }
    }
}

/* ══════════════════════════════════════════════════════════
   Scene 3: Main Menu
   ══════════════════════════════════════════════════════════ */

static void menu_action_particles(void)
{
    ui_engine_switch(&particles_scene.base, UI_TRANS_SLIDE_LEFT);
}

static void menu_action_cube(void)
{
    ui_engine_switch(&cube_scene.base, UI_TRANS_SLIDE_LEFT);
}

static void menu_action_settings(void)
{
    settings_load_draft();
    ui_engine_switch(&settings_scene.base, UI_TRANS_SLIDE_LEFT);
}

static void menu_action_about(void)
{
    ui_engine_switch(&about_scene, UI_TRANS_WIPE_LEFT);
}

static const ui_menu_item_t menu_items[] = {
    { "Particles",  menu_action_particles },
    { "Cube",       menu_action_cube },
    { "Settings",   menu_action_settings },
    { "About",      menu_action_about },
};

#if ENABLE_AUTO_DEMO
/* ══════════════════════════════════════════════════════════
   Auto-demo sequencer
   ══════════════════════════════════════════════════════════ */

static const ui_transition_t demo_transitions[] = {
    UI_TRANS_SLIDE_LEFT,
    UI_TRANS_SLIDE_RIGHT,
    UI_TRANS_SLIDE_UP,
    UI_TRANS_SLIDE_DOWN,
    UI_TRANS_WIPE_LEFT,
    UI_TRANS_WIPE_RIGHT,
    UI_TRANS_FADE,
};

static void demo_advance(void)
{
    static uint8_t step = 0;
    static ui_scene_t *scenes[] = {
        &particles_scene.base,
        &cube_scene.base,
        &about_scene,
        &main_menu.base,
    };
    static const uint8_t scene_count = sizeof(scenes) / sizeof(scenes[0]);

    uint8_t next_scene = (step + 1) % scene_count;
    ui_transition_t trans = demo_transitions[step %
        (sizeof(demo_transitions) / sizeof(demo_transitions[0]))];
    ui_engine_switch(scenes[next_scene], trans);
    step++;
}
#endif

static void app_handle_key_events(uint32_t events)
{
    ui_scene_t *current = ui_engine_current_scene();

    if (current == &main_menu.base) {
        if (events & KEY_EVENT_UP_SHORT) {
            ui_menu_up(&main_menu);
        }
        if (events & KEY_EVENT_DOWN_SHORT) {
            ui_menu_down(&main_menu);
        }
        if (events & KEY_EVENT_SHARP_SHORT) {
            ui_menu_select(&main_menu);
        }
        return;
    }

    if (current == &settings_scene.base) {
        settings_handle_key_events(events);
        return;
    }

    if (events & KEY_EVENT_SHARP_LONG) {
        ui_engine_switch(&main_menu.base, UI_TRANS_SLIDE_RIGHT);
    }
}

/* ══════════════════════════════════════════════════════════
   Main
   ══════════════════════════════════════════════════════════ */

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_I2C1_Init();
    MX_TIM6_Init();

    ssd1306_Init(&hi2c1);
    app_config_load();

    particles_scene_init();
    cube_scene_init();
    settings_scene_init();
    ui_menu_init(&main_menu, "Main Menu", menu_items,
                 sizeof(menu_items) / sizeof(menu_items[0]));

    ui_engine_init(&main_menu.base);
    key_input_init();

    if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK) {
        Error_Handler();
    }

#if ENABLE_AUTO_DEMO
    uint32_t last_switch = HAL_GetTick();
#endif

    while (1) {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);

        uint32_t events = key_input_get_events();
        if (!ui_engine_in_transition()) {
            app_handle_key_events(events);
        }

        ui_engine_update();

#if ENABLE_AUTO_DEMO
        if (!ui_engine_in_transition()) {
            if (HAL_GetTick() - last_switch >= 4000) {
                last_switch = HAL_GetTick();
                demo_advance();
            }
        } else {
            last_switch = HAL_GetTick();
        }
#endif
    }
}

/* ══════════════════════════════════════════════════════════
   HAL init (unchanged)
   ══════════════════════════════════════════════════════════ */

static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 7;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
        Error_Handler();
    }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET);

    GPIO_InitStruct.Pin = GPIO_PIN_1 | GPIO_PIN_3 | GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);
}

static void MX_I2C1_Init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 400000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
        Error_Handler();
    }
}

static void MX_TIM6_Init(void)
{
    htim6.Instance = TIM6;
    htim6.Init.Prescaler = 8399;
    htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim6.Init.Period = 99;
    htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim6) != HAL_OK) {
        Error_Handler();
    }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) {
        key_input_scan_isr();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
}
#endif
