#include "key_input.h"
#include "main.h"

#define KEY_DEBOUNCE_TICKS  3u
#define KEY_LONG_TICKS      80u

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    uint32_t short_event;
    uint32_t long_event;
    uint8_t stable_pressed;
    uint8_t last_raw_pressed;
    uint8_t debounce_ticks;
    uint16_t press_ticks;
    uint8_t long_sent;
} key_state_t;

static key_state_t keys[] = {
    { GPIOA, GPIO_PIN_1, KEY_EVENT_UP_SHORT,    0u,                   0, 0, 0, 0, 0 },
    { GPIOA, GPIO_PIN_3, KEY_EVENT_DOWN_SHORT,  0u,                   0, 0, 0, 0, 0 },
    { GPIOA, GPIO_PIN_5, KEY_EVENT_SHARP_SHORT, KEY_EVENT_SHARP_LONG, 0, 0, 0, 0, 0 },
};

static volatile uint32_t key_events;

void key_input_init(void)
{
    key_events = 0;

    for (uint8_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        keys[i].stable_pressed = 0;
        keys[i].last_raw_pressed = 0;
        keys[i].debounce_ticks = 0;
        keys[i].press_ticks = 0;
        keys[i].long_sent = 0;
    }
}

void key_input_scan_isr(void)
{
    for (uint8_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        key_state_t *key = &keys[i];
        uint8_t raw_pressed = HAL_GPIO_ReadPin(key->port, key->pin) == GPIO_PIN_RESET;

        if (raw_pressed != key->last_raw_pressed) {
            key->last_raw_pressed = raw_pressed;
            key->debounce_ticks = 0;
        } else if (key->debounce_ticks < KEY_DEBOUNCE_TICKS) {
            key->debounce_ticks++;
        }

        if (key->debounce_ticks == KEY_DEBOUNCE_TICKS &&
            key->stable_pressed != raw_pressed) {
            key->stable_pressed = raw_pressed;

            if (key->stable_pressed) {
                key->press_ticks = 0;
                key->long_sent = 0;
            } else if (!key->long_sent) {
                key_events |= key->short_event;
            }
        }

        if (key->stable_pressed) {
            if (key->press_ticks < UINT16_MAX) {
                key->press_ticks++;
            }

            if (!key->long_sent && key->long_event &&
                key->press_ticks >= KEY_LONG_TICKS) {
                key_events |= key->long_event;
                key->long_sent = 1;
            }
        }
    }
}

uint32_t key_input_get_events(void)
{
    uint32_t events;

    __disable_irq();
    events = key_events;
    key_events = 0;
    __enable_irq();

    return events;
}
