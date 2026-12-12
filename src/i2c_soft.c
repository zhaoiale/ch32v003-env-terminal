#include "ch32fun.h"
#include "board_config.h"
#include "i2c_soft.h"

// 软件 I2C，开漏输出 + 外部上拉。
// 100~150kHz：半周期 3us，足够兼容 AHT20 和 SSD1306。

#define I2C_DELAY() Delay_Us(3)

#define SCL_H() (I2C_PORT->BSHR = (1u << PIN_I2C_SCL))
#define SCL_L() (I2C_PORT->BSHR = (1u << (PIN_I2C_SCL + 16)))
#define SDA_H() (I2C_PORT->BSHR = (1u << PIN_I2C_SDA))
#define SDA_L() (I2C_PORT->BSHR = (1u << (PIN_I2C_SDA + 16)))

static inline uint8_t sda_read(void) {
    return (I2C_PORT->INDR >> PIN_I2C_SDA) & 1u;
}

static inline void sda_output(void) {
    I2C_PORT->CFGLR &= ~(0xFu << (4 * PIN_I2C_SDA));
    I2C_PORT->CFGLR |= (uint32_t)(GPIO_Speed_10MHz | GPIO_CNF_OUT_OD) << (4 * PIN_I2C_SDA);
}

static inline void sda_input(void) {
    I2C_PORT->CFGLR &= ~(0xFu << (4 * PIN_I2C_SDA));
    I2C_PORT->CFGLR |= (uint32_t)(GPIO_Speed_In | GPIO_CNF_IN_FLOATING) << (4 * PIN_I2C_SDA);
}

void i2c_init(void) {
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOC;

    // SCL / SDA 开漏输出，初始释放为高
    I2C_PORT->CFGLR &= ~(0xFu << (4 * PIN_I2C_SCL));
    I2C_PORT->CFGLR |= (uint32_t)(GPIO_Speed_10MHz | GPIO_CNF_OUT_OD) << (4 * PIN_I2C_SCL);
    sda_output();
    SCL_H();
    SDA_H();
    Delay_Ms(1);
}

static void i2c_start(void) {
    SDA_H();
    SCL_H();
    I2C_DELAY();
    SDA_L();
    I2C_DELAY();
    SCL_L();
    I2C_DELAY();
}

static void i2c_stop(void) {
    SDA_L();
    I2C_DELAY();
    SCL_H();
    I2C_DELAY();
    SDA_H();
    I2C_DELAY();
}

static void i2c_write_bit(uint8_t bit) {
    if (bit) SDA_H(); else SDA_L();
    I2C_DELAY();
    SCL_H();
    I2C_DELAY();
    SCL_L();
    I2C_DELAY();
}

static uint8_t i2c_read_bit(void) {
    uint8_t bit;
    sda_input();
    I2C_DELAY();
    SCL_H();
    I2C_DELAY();
    bit = sda_read();
    SCL_L();
    I2C_DELAY();
    sda_output();
    I2C_DELAY();
    return bit;
}

// 返回 0 表示收到 ACK
static uint8_t i2c_write_byte(uint8_t b) {
    uint8_t ack;
    for (uint8_t i = 0; i < 8; i++) {
        i2c_write_bit((b & 0x80u) != 0);
        b <<= 1;
    }
    ack = i2c_read_bit();
    return ack;
}

static uint8_t i2c_read_byte(uint8_t ack) {
    uint8_t b = 0;
    for (uint8_t i = 0; i < 8; i++) {
        b = (uint8_t)((b << 1) | i2c_read_bit());
    }
    i2c_write_bit(ack ? 0 : 1);  // 0: ACK, 1: NACK
    return b;
}

uint8_t i2c_write_raw(uint8_t addr, const uint8_t* data, uint8_t len) {
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr << 1)) != 0) {
        i2c_stop();
        return 1;
    }
    for (uint8_t i = 0; i < len; i++) {
        if (i2c_write_byte(data[i]) != 0) {
            i2c_stop();
            return 2;
        }
    }
    i2c_stop();
    return 0;
}

uint8_t i2c_read_raw(uint8_t addr, uint8_t* data, uint8_t len) {
    i2c_start();
    if (i2c_write_byte((uint8_t)((addr << 1) | 1)) != 0) {
        i2c_stop();
        return 1;
    }
    for (uint8_t i = 0; i < len; i++) {
        data[i] = i2c_read_byte(i + 1 < len);
    }
    i2c_stop();
    return 0;
}

uint8_t i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t* data, uint8_t len) {
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr << 1)) != 0) {
        i2c_stop();
        return 1;
    }
    if (i2c_write_byte(reg) != 0) {
        i2c_stop();
        return 2;
    }
    for (uint8_t i = 0; i < len; i++) {
        if (i2c_write_byte(data[i]) != 0) {
            i2c_stop();
            return 3;
        }
    }
    i2c_stop();
    return 0;
}

uint8_t i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t* data, uint8_t len) {
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr << 1)) != 0) {
        i2c_stop();
        return 1;
    }
    if (i2c_write_byte(reg) != 0) {
        i2c_stop();
        return 2;
    }
    i2c_start();
    if (i2c_write_byte((uint8_t)((addr << 1) | 1)) != 0) {
        i2c_stop();
        return 3;
    }
    for (uint8_t i = 0; i < len; i++) {
        data[i] = i2c_read_byte(i + 1 < len);
    }
    i2c_stop();
    return 0;
}

uint8_t i2c_ping(uint8_t addr) {
    i2c_start();
    const uint8_t ack = i2c_write_byte((uint8_t)(addr << 1));
    i2c_stop();
    return ack == 0;
}
