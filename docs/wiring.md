# 接线说明（CH32V003F4P6 / TSSOP20）

> 所有模块 3.3V 供电（WS2812 建议 5V）。上电前务必确认电源没有接反、共地。

## 引脚总表

| CH32V003 引脚 | 功能 | 接到 |
| --- | --- | --- |
| PC1 | I2C SCL | OLED SCL + AHT20 SCL |
| PC2 | I2C SDA | OLED SDA + AHT20 SDA |
| PC6 | SPI1 MOSI | WS2812 DIN |
| PC0 | GPIO 输出 | LED（串 330Ω 到 GND） |
| PD3 | GPIO 上拉输入 | 按键一端，另一端 GND |
| PD4 | USART1 RX | USB-TTL TX |
| PD5 | USART1 TX | USB-TTL RX |
| PD1 | SWIO | WCH-LinkE SWIO（烧录） |
| VDD / VSS | 3.3V / GND | 电源 |

## 1. OLED（SSD1306 128x64，I2C）

| OLED | CH32V003 |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| SCL | PC1 |
| SDA | PC2 |

- 地址默认 `0x3C`（有些模块背面电阻选择 `0x3D`，改 `board_config.h` 里的 `OLED_I2C_ADDR`）。
- 模块一般自带 4.7k 上拉；如果没有，SCL/SDA 各加一个 4.7k 到 3.3V。

## 2. AHT20（温湿度，I2C）

| AHT20 | CH32V003 |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| SCL | PC1 |
| SDA | PC2 |

- 和 OLED 共用 I2C 总线，地址 `0x38`，不冲突。
- 上电后等 40ms 再访问（代码里已处理）。

## 3. WS2812B

| WS2812 | 接到 |
| --- | --- |
| VDD | 5V（3.3V 也能亮，但偏暗/颜色偏） |
| GND | GND（必须和 MCU 共地） |
| DIN | PC6（SPI1_MOSI） |

- WS2812 的 DIN 高电平阈值约 0.7×VDD，5V 供电时 3.3V 逻辑处于临界。稳妥做法：
  - 用 3.3V 给 WS2812 供电（亮度低一点），或
  - 加一颗 74HCT245 / 电平转换，或
  - DIN 串 330Ω 并实测能识别（很多灯珠可以）。
- 灯珠电源脚并 100nF 电容。

## 4. 按键

```
PD3 ──┬── 按键 ── GND
      └── 内部上拉（代码已开）
```

- 短按：翻页；长按 1.2 秒：夜间模式。

## 5. 状态灯

```
PC0 ── 330Ω ── LED ── GND
```

- 采样时亮一下，方便看主循环节奏。

## 6. 串口（USB-TTL）

| USB-TTL | CH32V003 |
| --- | --- |
| TX | PD4（RX） |
| RX | PD5（TX） |
| GND | GND |

- 115200 8N1，3.3V 电平；不要用 5V TTL 直接接（除非模块有电平选择）。

## 7. 烧录（WCH-LinkE）

| WCH-LinkE | CH32V003 |
| --- | --- |
| SWIO | PD1 |
| GND | GND |
| 3V3 | 3.3V（可选，板子已供电则不用） |

- 烧录时如果识别不到，先给板子断电再上电，或者降低 SWIO 速率。

## 上电检查清单

- [ ] 3.3V 和 GND 没有短路
- [ ] OLED/AHT20 的 VCC 是 3.3V，不是 5V
- [ ] WS2812 共地
- [ ] I2C 有上拉（模块自带或外接 4.7k）
- [ ] 按键按下时 PD3 为低
- [ ] 串口 TX/RX 交叉接
