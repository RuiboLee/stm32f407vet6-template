#ifndef KEY_INPUT_H
#define KEY_INPUT_H

#include <stdint.h>

#define KEY_EVENT_UP_SHORT     (1u << 0)
#define KEY_EVENT_DOWN_SHORT   (1u << 1)
#define KEY_EVENT_SHARP_SHORT  (1u << 2)
#define KEY_EVENT_SHARP_LONG   (1u << 3)

void key_input_init(void);
void key_input_scan_isr(void);
uint32_t key_input_get_events(void);

#endif
