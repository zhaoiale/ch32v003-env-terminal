#ifndef _I2C_SOFT_H
#define _I2C_SOFT_H

#include <stdint.h>

void i2c_init(void);

uint8_t i2c_write_raw(uint8_t addr, const uint8_t* data, uint8_t len);
uint8_t i2c_read_raw(uint8_t addr, uint8_t* data, uint8_t len);
uint8_t i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t* data, uint8_t len);
uint8_t i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t* data, uint8_t len);
uint8_t i2c_ping(uint8_t addr);

#endif
