#include "ch32fun.h"
#include "board_config.h"
#include "i2c_soft.h"
#include "ssd1306.h"
#include "font8x8.h"

// 128x64 单色 OLED，页寻址。整屏缓存 1KB，按页标脏，只刷变化的页。
static uint8_t oled_buf[OLED_WIDTH * OLED_HEIGHT / 8];
static uint8_t oled_dirty;  // bit0..bit7 对应 8 个 page

static void oled_cmd(uint8_t cmd) {
    i2c_write_reg(OLED_I2C_ADDR, 0x00, &cmd, 1);
}

static void oled_data(const uint8_t* data, uint8_t len) {
    i2c_write_reg(OLED_I2C_ADDR, 0x40, data, len);
}

static void mark_dirty(int16_t y) {
    if (y < 0 || y >= OLED_HEIGHT) return;
    oled_dirty |= (uint8_t)(1u << (y >> 3));
}

uint8_t oled_init(void) {
    if (!i2c_ping(OLED_I2C_ADDR)) return 0;

    Delay_Ms(20);
    oled_cmd(0xAE);              // display off
    oled_cmd(0xD5); oled_cmd(0x80);  // clock div
    oled_cmd(0xA8); oled_cmd(0x3F);  // multiplex 64
    oled_cmd(0xD3); oled_cmd(0x00);  // display offset
    oled_cmd(0x40);              // start line 0
    oled_cmd(0x8D); oled_cmd(0x14);  // charge pump on
    oled_cmd(0x20); oled_cmd(0x00);  // horizontal addressing
    oled_cmd(0xA1);              // segment remap (左右正常)
    oled_cmd(0xC8);              // COM scan 反向 (上下正常)
    oled_cmd(0xDA); oled_cmd(0x12);  // COM pins
    oled_cmd(0x81); oled_cmd(0xCF);  // contrast
    oled_cmd(0xD9); oled_cmd(0xF1);  // pre-charge
    oled_cmd(0xDB); oled_cmd(0x40);  // VCOMH
    oled_cmd(0xA4);              // resume from RAM
    oled_cmd(0xA6);              // normal (not inverted)
    oled_cmd(0xAF);              // display on

    oled_clear();
    oled_flush();
    return 1;
}

void oled_clear(void) {
    for (uint16_t i = 0; i < sizeof(oled_buf); i++) oled_buf[i] = 0;
    oled_dirty = 0xFF;
}

void oled_flush(void) {
    for (uint8_t page = 0; page < 8; page++) {
        if (!(oled_dirty & (1u << page))) continue;
        oled_cmd((uint8_t)(0xB0 | page));
        oled_cmd(0x00);
        oled_cmd(0x10);
        oled_data(&oled_buf[page * OLED_WIDTH], OLED_WIDTH);
    }
    oled_dirty = 0;
}

void oled_set_contrast(uint8_t value) {
    oled_cmd(0x81);
    oled_cmd(value);
}

void oled_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) return;
    const uint16_t idx = (uint16_t)(y >> 3) * OLED_WIDTH + (uint16_t)x;
    const uint8_t mask = (uint8_t)(1u << (y & 7));
    if (color) {
        oled_buf[idx] |= mask;
    } else {
        oled_buf[idx] &= (uint8_t)~mask;
    }
    mark_dirty(y);
}

void oled_hline(int16_t x, int16_t y, int16_t w, uint8_t color) {
    for (int16_t i = 0; i < w; i++) oled_pixel(x + i, y, color);
}

void oled_vline(int16_t x, int16_t y, int16_t h, uint8_t color) {
    for (int16_t i = 0; i < h; i++) oled_pixel(x, y + i, color);
}

void oled_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color) {
    oled_hline(x, y, w, color);
    oled_hline(x, y + h - 1, w, color);
    oled_vline(x, y, h, color);
    oled_vline(x + w - 1, y, h, color);
}

void oled_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color) {
    for (int16_t j = 0; j < h; j++) oled_hline(x, y + j, w, color);
}

void oled_char(int16_t x, int16_t y, char c, uint8_t scale, uint8_t color) {
    if (scale == 0) scale = 1;
    const uint8_t ch = (uint8_t)c;
    const uint8_t* glyph = &fontdata[(uint16_t)ch << 3];

    for (uint8_t row = 0; row < 8; row++) {
        const uint8_t bits = glyph[row];
        for (uint8_t col = 0; col < 8; col++) {
            const uint8_t on = (bits & (0x80u >> col)) != 0;
            if (!on) continue;
            if (scale == 1) {
                oled_pixel(x + col, y + row, color);
            } else {
                oled_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

void oled_str(int16_t x, int16_t y, const char* s, uint8_t scale, uint8_t color) {
    if (scale == 0) scale = 1;
    while (*s) {
        oled_char(x, y, *s, scale, color);
        x += 8 * scale;
        if (x >= OLED_WIDTH) break;
        s++;
    }
}
