#ifndef _BOARD_CONFIG_H
#define _BOARD_CONFIG_H

// ============================================================
//  CH32V003F4P6 (TSSOP20) 引脚分配
//  接线图见 docs/wiring.md
// ============================================================

#define PIN_I2C_SCL   1   // PC1
#define PIN_I2C_SDA   2   // PC2
#define I2C_PORT      GPIOC

#define OLED_I2C_ADDR 0x3C
#define AHT20_I2C_ADDR 0x38

// WS2812 挂在 SPI1_MOSI(PC6)，用 SPI 编码 0/1 波形驱动
#define PIN_WS2812    6   // PC6
#define WS2812_SPI    SPI1

// 板载/外接状态灯
#define PIN_LED       0   // PC0
#define LED_PORT      GPIOC

// 按键：低电平按下，内部上拉
#define PIN_BTN       3   // PD3
#define BTN_PORT      GPIOD

#define UART_BAUD     115200

#define FW_VERSION_MAJOR 1
#define FW_VERSION_MINOR 0

#endif
