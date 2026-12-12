#include "ch32fun.h"
#include "board_config.h"
#include "i2c_soft.h"
#include "aht20.h"

// AHT20: 上电 40ms，读状态字节；未校准则发 0xBE 0x08 0x00 校准。
// 测量：0xAC 0x33 0x00，等 80ms，读 7 字节（状态 + 5 数据 + CRC）。

static uint8_t crc8(const uint8_t* data, uint8_t len) {
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

uint8_t aht20_init(void) {
    Delay_Ms(40);

    uint8_t status = 0;
    if (i2c_read_raw(AHT20_I2C_ADDR, &status, 1) != 0) return 0;

    if ((status & 0x08u) == 0) {  // bit3 = calibrated
        const uint8_t cmd[3] = {0xBE, 0x08, 0x00};
        if (i2c_write_raw(AHT20_I2C_ADDR, cmd, 3) != 0) return 0;
        Delay_Ms(10);
    }
    return 1;
}

uint8_t aht20_read(int16_t* temp_x100, uint16_t* hum_x100) {
    const uint8_t cmd[3] = {0xAC, 0x33, 0x00};
    if (i2c_write_raw(AHT20_I2C_ADDR, cmd, 3) != 0) return 0;

    Delay_Ms(80);

    uint8_t d[7] = {0};
    if (i2c_read_raw(AHT20_I2C_ADDR, d, 7) != 0) return 0;
    if (d[0] & 0x80u) return 0;             // busy
    if (crc8(d, 6) != d[6]) return 0;       // CRC 不对，丢弃这一帧

    const uint32_t raw_h = (((uint32_t)d[1] << 16) | ((uint32_t)d[2] << 8) | d[3]) >> 4;
    const uint32_t raw_t = (((uint32_t)(d[3] & 0x0Fu) << 16) | ((uint32_t)d[4] << 8) | d[5]);

    // 换算成 x100，全整数运算：
    // T = raw/2^20*200-50  ->  x100 = raw*20000/2^20 - 5000
    // H = raw/2^20*100     ->  x100 = raw*10000/2^20
    *temp_x100 = (int16_t)((int32_t)((raw_t * 20000u) >> 20) - 5000);
    *hum_x100 = (uint16_t)((raw_h * 10000u) >> 20);
    return 1;
}
