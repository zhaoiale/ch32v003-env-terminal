#ifndef _PROTO_H
#define _PROTO_H

#include <stdint.h>

// 帧格式：AA 55 LEN CMD DATA[LEN] CRC8
// CRC8: poly 0x07, init 0x00，覆盖 LEN/CMD/DATA

void proto_init(void);
void proto_poll(void);
void proto_send(uint8_t cmd, const uint8_t* data, uint8_t len);
void proto_report(int16_t temp_x100, uint16_t hum_x100, uint8_t flags, uint16_t uptime_s);
uint16_t proto_frames(void);

// 主循环取命令（取走即清空）
uint8_t proto_take_page(void);                 // 0xFF = 无
uint8_t proto_take_brightness(void);           // 0xFF = 无
uint16_t proto_take_interval_ms(void);         // 0 = 无
uint8_t proto_take_led(uint8_t* r, uint8_t* g, uint8_t* b);  // 1 = 有新颜色

#endif
