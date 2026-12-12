#include "ch32fun.h"
#include "board_config.h"
#include "proto.h"
#include "uart.h"

#define HEAD0 0xAA
#define HEAD1 0x55
#define MAX_PAYLOAD 16

// 命令字
#define CMD_PING         0x01
#define CMD_GET_DATA     0x02
#define CMD_SET_LED      0x03
#define CMD_SET_INTERVAL 0x04
#define CMD_SET_PAGE     0x05
#define CMD_SET_BRIGHT   0x06
#define CMD_GET_INFO     0x07

static uint16_t g_frames;

static uint8_t g_cmd_page = 0xFF;
static uint8_t g_cmd_bright = 0xFF;
static uint16_t g_cmd_interval = 0;
static uint8_t g_cmd_led_valid = 0;
static uint8_t g_cmd_led[3];

static uint8_t g_last_temp_hi;
static uint8_t g_last_temp_lo;
static uint8_t g_last_hum_hi;
static uint8_t g_last_hum_lo;
static uint8_t g_last_flags;
static uint16_t g_last_uptime;

static uint8_t crc8(const uint8_t* data, uint8_t len) {
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

void proto_init(void) {
    g_frames = 0;
    g_cmd_page = 0xFF;
    g_cmd_bright = 0xFF;
    g_cmd_interval = 2000;
    g_cmd_led_valid = 0;
    g_last_flags = 0;
    g_last_uptime = 0;
}

void proto_send(uint8_t cmd, const uint8_t* data, uint8_t len) {
    if (len > MAX_PAYLOAD) return;

    uint8_t out[5 + MAX_PAYLOAD];
    out[0] = HEAD0;
    out[1] = HEAD1;
    out[2] = len;
    out[3] = cmd;
    for (uint8_t i = 0; i < len; i++) out[4 + i] = data[i];
    out[4 + len] = crc8(&out[2], (uint8_t)(len + 2));
    uart_write(out, (uint16_t)(len + 5));
}

static void send_status(uint8_t cmd, int16_t temp_x100, uint16_t hum_x100, uint8_t flags,
                        uint16_t uptime_s) {
    const uint8_t payload[7] = {
        (uint8_t)(temp_x100 & 0xFF), (uint8_t)((temp_x100 >> 8) & 0xFF),
        (uint8_t)(hum_x100 & 0xFF), (uint8_t)((hum_x100 >> 8) & 0xFF),
        flags,
        (uint8_t)(uptime_s & 0xFF), (uint8_t)((uptime_s >> 8) & 0xFF),
    };
    g_last_temp_lo = payload[0];
    g_last_temp_hi = payload[1];
    g_last_hum_lo = payload[2];
    g_last_hum_hi = payload[3];
    proto_send(cmd, payload, sizeof(payload));
}

void proto_report(int16_t temp_x100, uint16_t hum_x100, uint8_t flags, uint16_t uptime_s) {
    g_last_flags = flags;
    g_last_uptime = uptime_s;
    send_status(0x82, temp_x100, hum_x100, flags, uptime_s);
}

static void handle_frame(uint8_t cmd, const uint8_t* data, uint8_t len) {
    g_frames++;

    switch (cmd) {
        case CMD_PING: {
            const uint8_t r[2] = {FW_VERSION_MAJOR, FW_VERSION_MINOR};
            proto_send(0x81, r, sizeof(r));
            break;
        }
        case CMD_GET_DATA: {
            const int16_t t = (int16_t)((uint16_t)g_last_temp_lo | ((uint16_t)g_last_temp_hi << 8));
            const uint16_t h = (uint16_t)((uint16_t)g_last_hum_lo | ((uint16_t)g_last_hum_hi << 8));
            const uint8_t payload[7] = {
                (uint8_t)(t & 0xFF), (uint8_t)((t >> 8) & 0xFF),
                (uint8_t)(h & 0xFF), (uint8_t)((h >> 8) & 0xFF),
                g_last_flags,
                (uint8_t)(g_last_uptime & 0xFF), (uint8_t)(g_last_uptime >> 8),
            };
            proto_send(0x82, payload, sizeof(payload));
            break;
        }
        case CMD_SET_LED: {
            if (len >= 3) {
                g_cmd_led[0] = data[0];
                g_cmd_led[1] = data[1];
                g_cmd_led[2] = data[2];
                g_cmd_led_valid = 1;
            }
            const uint8_t ok = (len >= 3) ? 0 : 1;
            proto_send(0x83, &ok, 1);
            break;
        }
        case CMD_SET_INTERVAL: {
            uint8_t ok = 1;
            if (len >= 2) {
                uint16_t v = (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
                if (v < 500) v = 500;
                if (v > 60000) v = 60000;
                g_cmd_interval = v;
                ok = 0;
            }
            const uint8_t r[3] = {ok, (uint8_t)(g_cmd_interval & 0xFF),
                                  (uint8_t)(g_cmd_interval >> 8)};
            proto_send(0x84, r, sizeof(r));
            break;
        }
        case CMD_SET_PAGE: {
            const uint8_t ok = (len >= 1 && data[0] <= 2) ? 0 : 1;
            if (ok == 0) g_cmd_page = data[0];
            proto_send(0x85, &ok, 1);
            break;
        }
        case CMD_SET_BRIGHT: {
            const uint8_t ok = (len >= 1) ? 0 : 1;
            if (ok == 0) g_cmd_bright = data[0];
            proto_send(0x86, &ok, 1);
            break;
        }
        case CMD_GET_INFO: {
            const uint8_t r[5] = {FW_VERSION_MAJOR, FW_VERSION_MINOR, 0x03,
                                  (uint8_t)(g_cmd_interval & 0xFF),
                                  (uint8_t)(g_cmd_interval >> 8)};
            proto_send(0x87, r, sizeof(r));
            break;
        }
        default: {
            const uint8_t r = cmd;
            proto_send(0xEE, &r, 1);
            break;
        }
    }
}

// 解析状态机：AA 55 LEN CMD DATA... CRC
void proto_poll(void) {
    enum { S_HEAD0, S_HEAD1, S_LEN, S_BODY };
    static uint8_t state = S_HEAD0;
    static uint8_t len;
    static uint8_t idx;
    static uint8_t buf[2 + MAX_PAYLOAD];  // CMD + DATA + CRC

    uint8_t b;
    while (uart_read_byte(&b)) {
        switch (state) {
            case S_HEAD0:
                if (b == HEAD0) state = S_HEAD1;
                break;
            case S_HEAD1:
                state = (b == HEAD1) ? S_LEN : (b == HEAD0 ? S_HEAD1 : S_HEAD0);
                break;
            case S_LEN:
                if (b > MAX_PAYLOAD) {
                    state = S_HEAD0;
                } else {
                    len = b;
                    idx = 0;
                    state = S_BODY;
                }
                break;
            case S_BODY:
                buf[idx++] = b;
                if (idx >= (uint8_t)(len + 2)) {  // CMD + DATA + CRC
                    const uint8_t crc = crc8(&buf[0], (uint8_t)(len + 1));
                    if (crc == buf[len + 1]) {
                        handle_frame(buf[0], &buf[1], len);
                    }
                    state = S_HEAD0;
                }
                break;
            default:
                state = S_HEAD0;
                break;
        }
    }
}

uint16_t proto_frames(void) { return g_frames; }

uint8_t proto_take_page(void) {
    const uint8_t v = g_cmd_page;
    g_cmd_page = 0xFF;
    return v;
}

uint8_t proto_take_brightness(void) {
    const uint8_t v = g_cmd_bright;
    g_cmd_bright = 0xFF;
    return v;
}

uint16_t proto_take_interval_ms(void) {
    const uint16_t v = g_cmd_interval;
    g_cmd_interval = 0;
    return v;
}

uint8_t proto_take_led(uint8_t* r, uint8_t* g, uint8_t* b) {
    if (!g_cmd_led_valid) return 0;
    *r = g_cmd_led[0];
    *g = g_cmd_led[1];
    *b = g_cmd_led[2];
    g_cmd_led_valid = 0;
    return 1;
}
