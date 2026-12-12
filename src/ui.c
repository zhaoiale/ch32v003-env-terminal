#include "ch32fun.h"
#include "board_config.h"
#include "ssd1306.h"
#include "ui.h"

#define HIST_SIZE 60

static uint8_t g_page;
static uint8_t g_brightness = 0xCF;
static int16_t g_hist[HIST_SIZE];
static uint8_t g_hist_count;
static uint8_t g_hist_pos;

static char* append_str(char* p, const char* s) {
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

static char* append_uint(char* p, uint32_t v) {
    char tmp[10];
    uint8_t n = 0;
    if (v == 0) {
        *p++ = '0';
        *p = 0;
        return p;
    }
    while (v > 0) {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (n > 0) *p++ = tmp[--n];
    *p = 0;
    return p;
}

static char* append_2digits(char* p, uint8_t v) {
    *p++ = (char)('0' + (v / 10) % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

static void fmt_temp(char* out, int16_t v) {
    char* p = out;
    int32_t x = v;
    if (x < 0) {
        *p++ = '-';
        x = -x;
    }
    p = append_uint(p, (uint32_t)(x / 100));
    *p++ = '.';
    *p++ = (char)('0' + (x % 100) / 10);
    *p = 0;
}

static void fmt_hum(char* out, uint16_t v) {
    char* p = out;
    p = append_uint(p, v / 100);
    *p++ = '.';
    *p++ = (char)('0' + (v % 100) / 10);
    *p = 0;
}

static void fmt_uptime(char* out, uint32_t sec) {
    uint32_t h = sec / 3600;
    uint32_t m = (sec % 3600) / 60;
    uint32_t s = sec % 60;
    if (h > 99) h = 99;
    char* p = out;
    p = append_2digits(p, (uint8_t)h);
    *p++ = ':';
    p = append_2digits(p, (uint8_t)m);
    *p++ = ':';
    p = append_2digits(p, (uint8_t)s);
    *p = 0;
}

static void draw_page_dots(void) {
    for (uint8_t i = 0; i < 3; i++) {
        if (i == g_page) {
            oled_fill_rect(118 + i * 4, 61, 3, 3, 1);
        } else {
            oled_rect(118 + i * 4, 61, 3, 3, 1);
        }
    }
}

static void draw_page_env(int16_t temp_x100, uint16_t hum_x100, uint8_t sensor_ok) {
    char buf[12];

    oled_str(0, 0, "ENV TERMINAL", 1, 1);
    if (sensor_ok) {
        oled_str(104, 0, "OK", 1, 1);
    } else {
        oled_str(96, 0, "ERR", 1, 1);
    }
    oled_hline(0, 9, 128, 1);

    oled_str(0, 13, "TEMP", 1, 1);
    fmt_temp(buf, temp_x100);
    oled_str(0, 23, buf, 2, 1);
    oled_str(68, 31, "C", 1, 1);

    oled_str(0, 42, "HUM", 1, 1);
    fmt_hum(buf, hum_x100);
    oled_str(32, 42, buf, 1, 1);
    oled_str(88, 42, "%", 1, 1);

    oled_str(0, 54, "CH32V003/AHT20", 1, 1);
    draw_page_dots();
}

static void draw_page_system(uint32_t uptime_s, uint16_t frames, uint16_t rx_overflow) {
    char buf[20];

    oled_str(0, 0, "SYSTEM INFO", 1, 1);
    oled_hline(0, 9, 128, 1);

    fmt_uptime(buf, uptime_s);
    oled_str(0, 13, "UPTIME", 1, 1);
    oled_str(56, 13, buf, 1, 1);

    oled_str(0, 23, "UART", 1, 1);
    oled_str(56, 23, "115200 8N1", 1, 1);

    oled_str(0, 33, "FRAMES", 1, 1);
    append_uint(buf, frames);
    oled_str(56, 33, buf, 1, 1);

    oled_str(0, 43, "RX OVF", 1, 1);
    append_uint(buf, rx_overflow);
    oled_str(56, 43, buf, 1, 1);

    oled_str(0, 53, "FW", 1, 1);
    buf[0] = (char)('0' + FW_VERSION_MAJOR);
    buf[1] = '.';
    buf[2] = (char)('0' + FW_VERSION_MINOR);
    buf[3] = 0;
    oled_str(56, 53, buf, 1, 1);

    draw_page_dots();
}

static void draw_page_trend(void) {
    oled_str(0, 0, "TEMP TREND", 1, 1);
    oled_hline(0, 9, 128, 1);

    // 10..40°C 映射到 y=50..16
    const int16_t y_bottom = 50;
    const int16_t y_top = 16;
    oled_hline(4, y_bottom, 120, 1);

    if (g_hist_count == 0) {
        oled_str(24, 30, "NO DATA", 1, 1);
        draw_page_dots();
        return;
    }

    int16_t tmin = 32767, tmax = -32768;
    for (uint8_t i = 0; i < g_hist_count; i++) {
        const uint8_t idx = (uint8_t)((g_hist_pos + HIST_SIZE - g_hist_count + i) % HIST_SIZE);
        const int16_t t = g_hist[idx];
        if (t < tmin) tmin = t;
        if (t > tmax) tmax = t;
    }

    for (uint8_t i = 0; i < g_hist_count; i++) {
        const uint8_t idx = (uint8_t)((g_hist_pos + HIST_SIZE - g_hist_count + i) % HIST_SIZE);
        int32_t t = g_hist[idx];
        if (t < 1000) t = 1000;
        if (t > 4000) t = 4000;
        const int16_t y = (int16_t)(y_bottom - (t - 1000) * (y_bottom - y_top) / 3000);
        const int16_t x = (int16_t)(4 + i * 2);
        if (y < y_bottom) oled_vline(x, y, (int16_t)(y_bottom - y), 1);
    }

    char a[8], b[8], buf[24];
    fmt_temp(a, tmin);
    fmt_temp(b, tmax);
    char* p = buf;
    p = append_str(p, "MIN ");
    p = append_str(p, a);
    p = append_str(p, "  MAX ");
    p = append_str(p, b);
    (void)p;
    oled_str(0, 54, buf, 1, 1);

    draw_page_dots();
}

void ui_init(void) {
    g_page = 0;
    g_hist_count = 0;
    g_hist_pos = 0;
    g_brightness = 0xCF;
    oled_set_contrast(g_brightness);
}

void ui_push_temp(int16_t temp_x100) {
    g_hist[g_hist_pos] = temp_x100;
    g_hist_pos = (uint8_t)((g_hist_pos + 1) % HIST_SIZE);
    if (g_hist_count < HIST_SIZE) g_hist_count++;
}

void ui_render(int16_t temp_x100, uint16_t hum_x100, uint8_t sensor_ok, uint32_t uptime_s,
               uint16_t frames, uint16_t rx_overflow) {
    oled_clear();
    switch (g_page) {
        case 0:
            draw_page_env(temp_x100, hum_x100, sensor_ok);
            break;
        case 1:
            draw_page_system(uptime_s, frames, rx_overflow);
            break;
        default:
            draw_page_trend();
            break;
    }
    oled_flush();
}

void ui_next_page(void) { g_page = (uint8_t)((g_page + 1) % 3); }

void ui_set_page(uint8_t page) {
    if (page < 3) g_page = page;
}

uint8_t ui_page(void) { return g_page; }

void ui_set_brightness(uint8_t value) {
    g_brightness = value;
    oled_set_contrast(value);
}

uint8_t ui_brightness(void) { return g_brightness; }

void ui_toggle_dim(void) {
    if (g_brightness > 0x60) {
        ui_set_brightness(0x2F);
    } else {
        ui_set_brightness(0xCF);
    }
}
