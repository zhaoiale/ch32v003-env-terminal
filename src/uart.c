#include "ch32fun.h"
#include "board_config.h"
#include "uart.h"

// USART1: TX=PD5, RX=PD4，115200 8N1。
// RX 用中断收进 64 字节环形缓冲，主循环慢慢解析，避免丢帧。

#define RX_BUF_SIZE 64

static volatile uint8_t rx_buf[RX_BUF_SIZE];
static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;
static volatile uint16_t rx_overflow;

void uart_init(void) {
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1;

    // PD5 TX: 复用推挽
    GPIOD->CFGLR &= ~(0xFu << (4 * 5));
    GPIOD->CFGLR |= (uint32_t)(GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF) << (4 * 5);

    // PD4 RX: 浮空输入
    GPIOD->CFGLR &= ~(0xFu << (4 * 4));
    GPIOD->CFGLR |= (uint32_t)(GPIO_Speed_In | GPIO_CNF_IN_FLOATING) << (4 * 4);

    USART1->CTLR1 = USART_WordLength_8b | USART_Parity_No | USART_Mode_Tx | USART_Mode_Rx;
    USART1->CTLR2 = USART_StopBits_1;
    USART1->CTLR3 = USART_HardwareFlowControl_None;
    USART1->BRR = (uint16_t)((FUNCONF_SYSTEM_CORE_CLOCK + UART_BAUD / 2) / UART_BAUD);

    USART1->CTLR1 |= CTLR1_UE_Set;
    USART1->CTLR1 |= USART_CTLR1_RXNEIE;

    NVIC_EnableIRQ(USART1_IRQn);

    rx_head = 0;
    rx_tail = 0;
    rx_overflow = 0;
}

void USART1_IRQHandler(void) __attribute__((interrupt));
void USART1_IRQHandler(void) {
    if (USART1->STATR & USART_STATR_RXNE) {
        const uint8_t b = (uint8_t)USART1->DATAR;
        const uint8_t next = (uint8_t)((rx_head + 1) % RX_BUF_SIZE);
        if (next != rx_tail) {
            rx_buf[rx_head] = b;
            rx_head = next;
        } else {
            rx_overflow++;
        }
    }
}

uint8_t uart_read_byte(uint8_t* out) {
    if (rx_tail == rx_head) return 0;
    *out = rx_buf[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1) % RX_BUF_SIZE);
    return 1;
}

void uart_write(const uint8_t* data, uint16_t len) {
    for (uint16_t i = 0; i < len; i++) {
        while (!(USART1->STATR & USART_STATR_TXE)) {
        }
        USART1->DATAR = data[i];
    }
    while (!(USART1->STATR & USART_STATR_TC)) {
    }
}

void uart_write_str(const char* s) {
    while (*s) {
        while (!(USART1->STATR & USART_STATR_TXE)) {
        }
        USART1->DATAR = (uint8_t)*s++;
    }
    while (!(USART1->STATR & USART_STATR_TC)) {
    }
}

uint16_t uart_rx_overflow(void) {
    return rx_overflow;
}
