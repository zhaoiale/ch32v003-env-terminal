#include "ch32fun.h"
#include "board_config.h"
#include "ws2812.h"

// 用 SPI 把 1 个 WS2812 位编码成 3 个 SPI 位：
//   0 -> 100 (高 0.33us)
//   1 -> 110 (高 0.67us)
// SPI = 48MHz/16 = 3MHz，3 位 = 1.0us，接近 WS2812B 的 1.25us。
// 比 bit-bang 稳，不会被编译器优化/中断打断。

static uint8_t g_brightness = 255;

static void spi_tx(uint8_t b) {
    while (!(WS2812_SPI->STATR & SPI_STATR_TXE)) {
    }
    WS2812_SPI->DATAR = b;
}

static void ws2812_send_byte(uint8_t v) {
    uint32_t packed = 0;
    for (uint8_t i = 0; i < 8; i++) {
        const uint8_t bit = (v & (0x80u >> i)) ? 1 : 0;
        packed = (packed << 3) | (bit ? 0x6u : 0x4u);
    }
    spi_tx((uint8_t)(packed >> 16));
    spi_tx((uint8_t)(packed >> 8));
    spi_tx((uint8_t)packed);
}

void ws2812_init(void) {
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOC | RCC_APB2Periph_SPI1;

    GPIOC->CFGLR &= ~(0xFu << (4 * PIN_WS2812));
    GPIOC->CFGLR |= (uint32_t)(GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF) << (4 * PIN_WS2812);

    WS2812_SPI->CTLR1 = SPI_CTLR1_MSTR | SPI_CTLR1_SSM | SPI_CTLR1_SSI |
                        SPI_CTLR1_BR_1 | SPI_CTLR1_BR_0;  // /16 -> 3MHz
    WS2812_SPI->CTLR2 = 0;
    WS2812_SPI->CTLR1 |= SPI_CTLR1_SPE;

    ws2812_off();
}

void ws2812_set_brightness(uint8_t brightness) {
    g_brightness = brightness;
}

void ws2812_set(uint8_t r, uint8_t g, uint8_t b) {
    r = (uint8_t)((uint16_t)r * g_brightness / 255u);
    g = (uint8_t)((uint16_t)g * g_brightness / 255u);
    b = (uint8_t)((uint16_t)b * g_brightness / 255u);

    // WS2812 数据顺序是 GRB
    ws2812_send_byte(g);
    ws2812_send_byte(r);
    ws2812_send_byte(b);

    while (WS2812_SPI->STATR & SPI_STATR_BSY) {
    }
    Delay_Us(80);  // reset latch
}

void ws2812_off(void) {
    ws2812_set(0, 0, 0);
}
