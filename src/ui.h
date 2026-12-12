#ifndef _UI_H
#define _UI_H

#include <stdint.h>

void ui_init(void);
void ui_render(int16_t temp_x100, uint16_t hum_x100, uint8_t sensor_ok, uint32_t uptime_s,
               uint16_t frames, uint16_t rx_overflow);

void ui_next_page(void);
void ui_set_page(uint8_t page);
uint8_t ui_page(void);

void ui_set_brightness(uint8_t value);
uint8_t ui_brightness(void);
void ui_toggle_dim(void);

void ui_push_temp(int16_t temp_x100);

#endif
