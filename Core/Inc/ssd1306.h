#ifndef __SSD1306_H
#define __SSD1306_H

#include "main.h"

#define SSD1306_I2C_ADDR       (0x3C << 1)
#define SSD1306_WIDTH          128
#define SSD1306_HEIGHT         64
#define SSD1306_BUFFER_SIZE    (SSD1306_WIDTH * SSD1306_HEIGHT / 8)

void ssd1306_Init(I2C_HandleTypeDef *hi2c);
void ssd1306_Fill(uint8_t color);
void ssd1306_UpdateScreen(void);
void ssd1306_DrawPixel(uint8_t x, uint8_t y, uint8_t color);
void ssd1306_DrawChar(uint8_t x, uint8_t y, char ch, uint8_t color);
void ssd1306_DrawString(uint8_t x, uint8_t y, const char *str, uint8_t color);
void ssd1306_SetCursor(uint8_t x, uint8_t y);
void ssd1306_WriteString(const char *str, uint8_t color);
void ssd1306_DrawLine(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t color);
void ssd1306_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
uint8_t *ssd1306_GetFramebuffer(void);

#endif
