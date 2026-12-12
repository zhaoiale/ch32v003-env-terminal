#ifndef _UART_H
#define _UART_H

#include <stdint.h>

void uart_init(void);
void uart_write(const uint8_t* data, uint16_t len);
void uart_write_str(const char* s);
uint8_t uart_read_byte(uint8_t* out);  // 1 = 读到，0 = 没数据
uint16_t uart_rx_overflow(void);

#endif
