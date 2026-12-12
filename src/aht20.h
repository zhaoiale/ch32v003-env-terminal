#ifndef _AHT20_H
#define _AHT20_H

#include <stdint.h>

// 返回值：1 = 初始化成功，0 = 没找到传感器
uint8_t aht20_init(void);

// 温度 / 湿度都放大 100 倍，避免浮点库：25.43°C -> 2543
// 返回值：1 = 读取成功，0 = 读取失败（数据保持原值）
uint8_t aht20_read(int16_t* temp_x100, uint16_t* hum_x100);

#endif
