# ch32v003-env-terminal

> 用 1 块多钱的 CH32V003 做的桌面环境监测终端：AHT20 测温湿度，0.96 寸 OLED 显示，WS2812 当状态灯，串口用一套带 CRC 的二进制协议跟上位机通信。
>
> 主控是沁恒 CH32V003F4P6（RISC-V，16KB Flash / 2KB RAM），整机 BOM 不到 30 块。

## 为什么用 CH32V003

- **便宜**：常见 TSSOP20 版本单价一块多，比 STM32F103 便宜一个数量级；
- **够用**：48MHz RV32EC、16KB Flash、2KB RAM、ADC、I2C、SPI、USART 全都有；
- **工具链开放**：`riscv64-unknown-elf-gcc` + [ch32fun](https://github.com/cnlohr/ch32fun) 就能编，不需要装几个 G 的 IDE；
- **好焊**：TSSOP20 手焊不难，打样板直接能上。

这个项目把它的外设基本都用上了：软件 I2C（AHT20 + OLED 共用总线）、SPI 编码驱动 WS2812、USART 中断收包、IWDG 看门狗、GPIO 按键。

## 功能

- **温湿度采集**：AHT20，I2C 地址 0x38，带 CRC8 校验，整数定点换算（不引入浮点库）
- **OLED 显示**：SSD1306 128x64，三页 UI：
  1. 环境页：温度（大字号）、湿度、传感器状态
  2. 系统页：uptime、串口参数、收帧数、溢出计数、固件版本
  3. 趋势页：最近 60 个采样点的温度柱状图 + 最小/最大值
- **WS2812 状态灯**：按温度绿/黄/红，传感器异常蓝色；SPI 编码，不靠 `nop` 延时
- **按键**：短按翻页，长按 1.2s 切换夜间模式（OLED 调暗）
- **串口协议**：115200 8N1，`AA 55 LEN CMD DATA CRC8`，支持查询数据、设灯色、设上报周期、切页面、调亮度；每 2 秒主动上报一帧
- **可靠性**：IWDG 约 3.3 秒喂狗；UART 环形缓冲 + 状态机解析，噪声不会卡死
- **自动轮播**：8 秒无操作自动翻页

## 硬件清单

| 器件 | 型号 | 说明 |
| --- | --- | --- |
| 主控 | CH32V003F4P6 | TSSOP20，48MHz，16KB/2KB |
| 温湿度 | AHT20 | I2C 0x38，3.3V |
| 显示屏 | SSD1306 0.96" | 128x64，I2C 0x3C |
| 状态灯 | WS2812B | 1 颗，5V 供电（3.3V 也能亮但偏暗） |
| 按键 | 6x6 轻触 | PD3 对地，内部上拉 |
| 串口 | CH340 / CP2102 | 3.3V TTL |
| 下载器 | WCH-LinkE | SWIO = PD1 |

详细接线见 [`docs/wiring.md`](docs/wiring.md)。

## 编译

### 依赖

```bash
# Ubuntu / WSL
sudo apt install -y gcc-riscv64-unknown-elf make
```

不需要 CMake，直接用 Makefile。

### 编译

```bash
make build
```

产物：

```
main.elf   # 带符号，调试用
main.hex   # 烧录用
main.bin   # 烧录用
main.map   # 内存布局
```

当前占用（`-Os`）：

```
FLASH:  8320 B / 16 KB  (50.8%)
RAM:    1264 B / 2 KB   (61.7%)
```

### 烧录

**方式 A：MounRiver Studio（图形化）**

1. 新建 CH32V003 工程或直接打开 `main.hex`；
2. 选择 WCH-LinkE，SWIO 接 PD1；
3. Download。

**方式 B：ch32fun 的 minichlink（命令行）**

```bash
git clone https://github.com/cnlohr/ch32v003fun
make -C ch32v003fun/minichlink
./ch32v003fun/minichlink/minichlink -w main.bin flash -b
```

> 注意：`make flash` 目标依赖本仓库没有内置的 minichlink，所以默认只编不烧。
> 烧录前确认 3.3V 供电、SWIO(PD1) 和 GND 接好。

## 串口协议

帧格式：

```
AA 55 | LEN | CMD | DATA[LEN] | CRC8
```

- CRC8：poly `0x07`，init `0x00`，覆盖 `LEN/CMD/DATA`
- 多字节小端

| CMD | 功能 | 请求 DATA | 应答 |
| --- | --- | --- | --- |
| `0x01` | PING | 无 | `0x81` + 版本号 2B |
| `0x02` | 读数据 | 无 | `0x82` + 温度 int16 + 湿度 uint16 + flags + uptime uint16 |
| `0x03` | 设灯色 | R,G,B | `0x83` + 结果 |
| `0x04` | 设上报周期 | uint16 ms | `0x84` + 结果 + 实际周期 |
| `0x05` | 切页面 | 0/1/2 | `0x85` + 结果 |
| `0x06` | 调亮度 | 0-255 | `0x86` + 结果 |
| `0x07` | 读信息 | 无 | `0x87` + 版本 + 芯片标识 + 周期 |

完整字段和示例见 [`docs/protocol.md`](docs/protocol.md)，里面附了 Python 上位机脚本。

## 设计点（面试可以讲）

1. **软件 I2C 用开漏 + 外部上拉**，而不是推挽硬拉：总线仲裁/从机拉低时才不会烧 IO；SCL/SDA 半周期 3us，约 150kHz。
2. **AHT20 全整数运算**：`((raw * 20000) >> 20) - 5000` 得到 x100 温度，避免在 RV32EC 上链接软浮点库，省 Flash。
3. **WS2812 用 SPI 编码**：1 个 LED 位 → 3 个 SPI 位（`100` / `110`），3MHz 下 3 位 = 1us，时序由硬件移位寄存器保证，不会被中断拉歪。
4. **OLED 页缓存 + 脏页刷新**：1KB 显存，按 8 页标记，只刷变化的页，减少 I2C 占用。
5. **UART 中断 + 环形缓冲 + 状态机**：中断里只收字节，解析放在主循环；CRC 不过直接丢帧，噪声不会让协议卡死。
6. **IWDG 兜底**：I2C 被拔线、传感器死锁时 3.3 秒复位，设备能自恢复。
7. **资源账算清楚**：Flash 50%、RAM 61%，给后续加功能留了余量。

## 目录

```
ch32v003-env-terminal/
├── main.c                 # 初始化、主循环、按键、采样、页面调度
├── src/
│   ├── board_config.h     # 引脚分配（改板子只改这里）
│   ├── funconfig.h        # 时钟/打印配置
│   ├── i2c_soft.c/.h      # 软件 I2C（开漏）
│   ├── aht20.c/.h         # 温湿度传感器 + CRC8
│   ├── ssd1306.c/.h       # OLED 驱动 + 脏页刷新
│   ├── ws2812.c/.h        # SPI 编码驱动 WS2812
│   ├── uart.c/.h          # USART1 + RX 环形缓冲
│   ├── proto.c/.h         # 帧解析/命令处理/主动上报
│   ├── ui.c/.h            # 三页界面
│   └── font8x8.h          # 8x8 字库（来自 ch32fun extralibs）
├── third_party/
│   ├── ch32fun/           # ch32fun 最小运行时（MIT）
│   └── misc/libgcc.a      # rv32ec 的 libgcc（ch32fun 提供）
├── docs/
│   ├── wiring.md
│   ├── protocol.md
│   ├── architecture.html
│   └── interview.md
└── Makefile
```

## 测试情况（如实说）

- 代码在 WSL + `riscv64-unknown-elf-gcc 13.2.0` 下编译通过，Flash/RAM 占用如上；
- **手头没有实物，未做上电实测**；接线文档里标了上电前要确认的点（3.3V、共地、上拉、WS2812 电平）；
- 协议解析、CRC、整数换算逻辑是纯函数，容易用上位机脚本先验证。

## 可以继续做

- STOP 模式 + RTC 唤醒，把平均电流从 mA 级压到 uA 级；
- I2C 加超时/总线恢复（现在靠 IWDG 兜底）；
- 多合一体积更小的 PCB，做成 USB 供电的桌面小件；
- 上位机做成 Web Serial，插上就能看曲线。

## License

MIT，见 [LICENSE](LICENSE)。ch32fun 与字库的许可见 [NOTICE](NOTICE)。
