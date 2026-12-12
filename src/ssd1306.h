#ifndef _SSD1306_H
#define _SSD1306_H

#include <stdint.h>

#define OLED_WIDTH  128
#define OLED_HEIGHT 64

uint8_t oled_init(void);
void oled_clear(void);
void oled_flush(void);
void oled_set_contrast(uint8_t value);

void oled_pixel(int16_t x, int16_t y, uint8_t color);
void oled_hline(int16_t x, int16_t y, int16_t w, uint8_t color);
void oled_vline(int16_t x, int16_t y, int16_t h, uint8_t color);
void oled_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void oled_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);

void oled_char(int16_t x, int16_t y, char c, uint8_t scale, uint8_t color);
void oled_str(int16_t x, int16_t y, const char* s, uint8_t scale, uint8_t color);

#endif
