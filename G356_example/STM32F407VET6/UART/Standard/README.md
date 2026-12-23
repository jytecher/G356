# G356 AHRS 陀螺仪模块 UART 接收示例工程 (STM32F407VET6, StdPeriph)

> 当前固件出厂和恢复出厂默认输出 48 字节常用扩展帧（`AA 55 04 2E`）；下方 56 字节布局仅描述可选的历史兼容帧。SPI 示例优先使用 `G356_ReadFrame()`，UART 解析器根据 Type/Length 自动确定帧长。完整格式参见根目录 `communication_protocol.md`。

## 技术支持与购买

如需获取产品资料、示例代码更新或使用支持：

### QQ 技术交流群：1047015163

如需购买 G356 模块，请在淘宝搜索 `JYTech`。
---

G356 是 Jytecher（原Jytecher（原JYTech），深圳市龙岗区矩誉科技工作室）自主研发的六轴 AHRS 陀螺仪模块，内部集成三轴陀螺仪、三轴加速度计和姿态解算固件，可输出加速度、角速度、姿态角、温度以及原始惯性数据。本示例工程用于演示如何在不同 MCU 平台上通过 SPI 或 UART 接收并解析 G356 遥测数据，便于用户快速评估模块并将驱动代码移植到自己的产品中。

本工程使用 STM32F4xx Standard Peripheral Library，在 STM32F407VET6 上通过 USART2 接收 G356 模块主动输出的默认 48 字节常用扩展帧，并通过 USART1 打印解析结果。

## 引脚连接

| G356 模块 | STM32F407VET6 | 说明 |
| --- | --- | --- |
| VIN | 5V（推荐） | 模块供电，3.3V~12V，带 -20V 防反接保护 |
| GND | GND | 共地 |
| TXD | PA3 / USART2_RX | G356 输出遥测数据 |
| RXD | PA2 / USART2_TX | 需要发送下行命令时连接 |
| 调试串口 TX | PA9 / USART1_TX | 接 USB-TTL RX |
| 调试串口 RX | PA10 / USART1_RX | 通常可不接 |

G356 UART 出厂默认 115200, 8N1；如果你已通过上位机修改波特率，请同步调整 `USART2_G356_Init()` 的参数。

## 56 字节兼容帧

| 偏移 | 字段 | 类型 | 说明 |
| --- | --- | --- | --- |
| 0 | Header0 | uint8_t | 0xAA |
| 1 | Header1 | uint8_t | 0x55 |
| 2 | Type | uint8_t | 0x02 |
| 3 | Length | uint8_t | 0x36 |
| 4 ~ 9 | Accel X/Y/Z | int16_t | 除以 2048 转换为 g |
| 10 ~ 15 | Gyro X/Y/Z | int16_t | 除以 8.2 转换为 dps |
| 16 ~ 27 | Roll/Pitch/Yaw | float | 单位 degree |
| 28 ~ 29 | Temperature | int16_t | 除以 100 转换为摄氏度 |
| 30 ~ 53 | Raw Accel/Gyro | float[6] | 未量化、未扣校准 offset 的原始浮点值 |
| 54 | Checksum | uint8_t | 字节 2 到 53 的累加和 |
| 55 | Tail | uint8_t | 0x5A |

## 代码结构

- `HARDWARE/G356/g356_driver.c/h`：UART 字节流状态机、协议校验和字段换算，陀螺仪量程为 ±4000dps，`G356_GYRO_LSB_PER_DPS = 8.2f`。
- `SYSTEM/usart`：USART1 调试输出、USART2 G356 链路。
- `USER/main.c`：168MHz HSI PLL 时钟、外设初始化、逐字节接收和打印。

Keil 中打开 `Standard.uvprojx` 即可编译。



## 2026-10-13 发布更新

对应 G356 固件 **1.3.3** 与 JYTech AHRS Studio **1.6.19**（兼容 1.6.4 及以上）。官网：[www.jytecher.com](https://www.jytecher.com)。

- 新设备默认 48 字节常用扩展帧，旧设备升级保留有效配置；恢复波特率后使用 56 字节兼容帧。
- 接收器支持 22/48/56/72 字节预设、自定义字段和 42/68/92 字节采样时间帧。UART 按 Type/Length 识别；SPI 自动读取接口须在同一次 CS 内先读帧头、再读余下字节。
- 模块支持 SPI 应用层配置与查询；各 MCU 工程保留遥测接收演示，双向命令参考 SDK 的 `g356_spi.h` 与 `SPI_Command/spi_app_client.py`。Bootloader 升级仍走 UART。
- 最新解析与数据结构采用 `g356_wire.h`，复制平台驱动时须一起复制；缓冲区使用 `G356_MAX_FRAME_SIZE`（92），普通字段检查 `valid_fields`，时间字段检查 `has_sample_time`。
- 时间格式由上位机“基础配置 → 遥测帧格式”选择；没有独立模式开关。仅含四元数时 Euler/Accel 等字段不存在，不能继续把它们当有效数据。
- 新固件使用单发；旧固件双发仅用于兼容，动作可能执行两次。上位机按设备能力选择单发或双发。
- SPI 新命令首次联调从 100kHz 开始，CS 高电平至少 100µs、CS 拉低后至少 100µs；时间应答读取留至少 1ms。工程原有 1.3125/2MHz 是参考配置，须在客户板上验证。CS 高电平时停止 SCLK。

完整线协议与时间交换：[G356 公开通信协议](../../../PROTOCOL.md)。移植入口：[G356 SDK](../../../G356_SDK/README.md)。
