# 串口协议 v1.0

- 物理层：USART1，115200 8N1，3.3V TTL
- 多字节字段：**小端**
- 帧头：`AA 55`

## 帧格式

```
偏移   长度   字段
0      1     0xAA
1      1     0x55
2      1     LEN        DATA 的字节数（0~16）
3      1     CMD        命令字
4      LEN   DATA       负载
4+LEN  1     CRC8       覆盖 LEN、CMD、DATA
```

CRC8 参数：

- 多项式 `0x07`
- 初始值 `0x00`
- 不反转，不异或输出

计算范围：从 LEN 开始，到 DATA 最后一个字节（共 `LEN + 2` 字节）。

## 命令表

| CMD | 名称 | 方向 | 请求 DATA | 应答 CMD | 应答 DATA |
| --- | --- | --- | --- | --- | --- |
| `0x01` | PING | 主机→设备 | 无 | `0x81` | `major, minor` |
| `0x02` | GET_DATA | 主机→设备 | 无 | `0x82` | 见下 |
| `0x03` | SET_LED | 主机→设备 | `R, G, B` | `0x83` | `0=成功` |
| `0x04` | SET_INTERVAL | 主机→设备 | `uint16 ms` | `0x84` | `结果, 周期低, 周期高` |
| `0x05` | SET_PAGE | 主机→设备 | `page(0..2)` | `0x85` | `0=成功` |
| `0x06` | SET_BRIGHT | 主机→设备 | `0..255` | `0x86` | `0=成功` |
| `0x07` | GET_INFO | 主机→设备 | 无 | `0x87` | `major, minor, 0x03, 周期低, 周期高` |
| `0x82` | REPORT | 设备→主机 | — | — | 同 GET_DATA |
| `0xEE` | ERROR | 设备→主机 | — | — | 原始 CMD |

设备默认每 2000ms 主动上报一帧 `0x82`；`SET_INTERVAL` 可改（500~60000ms）。

## 0x82 数据负载（7 字节）

| 偏移 | 类型 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | int16 | temp_x100 | 温度 ×100，如 2543 = 25.43°C |
| 2 | uint16 | hum_x100 | 湿度 ×100，如 4820 = 48.20%RH |
| 4 | uint8 | flags | bit0 传感器 OK；bit2 温度 ≥30°C |
| 5 | uint16 | uptime_s | 运行秒数（低 16 位，约 18 小时回绕） |

## 示例

PING（无负载）：

```
AA 55 00 01 07
```

- LEN=0x00，CMD=0x01
- CRC 覆盖 `00 01`，结果 `0x07`

设备应答：

```
AA 55 02 81 01 00 xx
```

表示固件 1.0，CRC 由脚本计算。

## 上位机脚本

仓库里带了一个最小 Python 示例：`tools/host_demo.py`（需要 `pip install pyserial`）。

```bash
python tools/host_demo.py --port COM5 --page 2
python tools/host_demo.py --port /dev/ttyUSB0 --led 255,0,0 --interval 1000
```

脚本会打印设备主动上报的温度/湿度，并把指定命令发下去。

## 调试建议

1. 先只接 TX/RX/GND，用脚本发 PING，看到 `0x81` 说明链路通；
2. 再看 `0x82` 上报，确认温湿度在合理范围；
3. 如果 CRC 一直错，检查波特率、共地、TX/RX 是否交叉；
4. 如果设备没反应，检查 PD5/PD4 是否被别的功能占用（本工程没有重映射）。
