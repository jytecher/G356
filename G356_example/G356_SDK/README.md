# G356 SDK

这是推荐优先使用的跨平台 G356 驱动。客户不需要先读完所有示例工程，只要把本目录复制进自己的工程，然后补上少量底层 UART/SPI 函数即可。

## 最快用法

1. 复制整个 `G356_SDK/` 到客户工程。
2. 打开 `g356_config.h`，选择 `G356_USE_UART` 或 `G356_USE_SPI`。
3. 复制 `g356_port_template.c` 到自己的工程，按注释实现 UART/SPI 底层函数。
4. UART 项目中，推荐用 RX 中断或 DMA 持续接收，并把每个字节喂给 `G356_FeedByte()`。

## UART 推荐接收方式

G356 UART 是连续输出流。真实产品、机器人、小车、云台、飞控等实时项目中，推荐用 UART RX 中断或 DMA 连续接收，主循环只读取最新解析结果。

```c
#include "g356.h"

static G356_Handle_t g356;
static volatile bool g356_new_data;

void uart_rx_isr_or_callback(uint8_t byte)
{
    if (G356_FeedByte(&g356, byte) == G356_RESULT_OK) {
        g356_new_data = true;
    }
}

int main(void)
{
    board_init();
    G356_Init(&g356);
    uart_start_rx_interrupt_or_dma();

    while (1) {
        if (g356_new_data) {
            g356_new_data = false;
            float roll = g356.data.roll;
            float pitch = g356.data.pitch;
            float yaw = g356.data.yaw;
            (void)roll;
            (void)pitch;
            (void)yaw;
        }
    }
}
```

## UART 轮询方式

`G356_Update()` 仍然保留，适合快速验证、PC 工具、Arduino 简单程序，或者从“软件环形缓冲区”里取字节：

```c
while (1) {
    if (G356_Update(&g356) == G356_RESULT_OK) {
        // g356.data 已更新
    }
}
```

注意：不要在低频主循环里直接轮询 MCU 硬件 UART FIFO。应用里如果还有显示刷新、printf、PID、无线通信等耗时任务，可能导致 UART FIFO overrun，表现为校验失败、丢帧或姿态跳变。

## 需要实现的底层函数

UART 轮询或环形缓冲区接收：

```c
int G356_PortUartReadByte(uint8_t *byte);
```

返回 `1` 表示读到一个字节，返回 `0` 表示当前没有字节，返回负数表示硬件错误。推荐让 UART ISR/DMA 先把数据放进 ring buffer，再由这个函数从 ring buffer 取数据。

如果要发送校准、归零、恢复出厂等下行命令，还要实现：

```c
int G356_PortUartWrite(const uint8_t *data, uint16_t len);
void G356_PortDelayMs(uint32_t ms);
```

SPI 读取遥测：

```c
int G356_PortSpiReadFrame(uint8_t *rx, uint16_t len);
```

这个函数内部要完成一次完整 SPI 事务：CS 拉低，连续读取 `len` 字节，CS 拉高。默认 `len=48`。选择56/72/22字节预设后，调用 `G356_SetExpectedTelemetryFormat()` 设置期望长度；自定义输出调用 `G356_SetExpectedTelemetryFields()`。不要把同一帧拆成多次 CS 读取；模块会把每次 CS 低电平期间的输出视为一帧快照。

## 常用命令

```c
G356_SendCommandRepeated(G356_CMD_GYRO_CALIBRATE, 0);
G356_SendCommandRepeated(G356_CMD_ZERO_YAW, 0);
G356_SendCommandRepeated(G356_CMD_SET_OUTPUT_CHANNEL, G356_CHANNEL_UART);
G356_SendCommandRepeated(G356_CMD_SET_ODR_DIVIDER, G356_ODR_100HZ);
G356_SendCommandRepeated(G356_CMD_SET_TELEMETRY_FORMAT, G356_TELEMETRY_QUATERNION_72);
G356_SendCommandRepeated(G356_CMD_SET_TELEMETRY_FORMAT, G356_TELEMETRY_COMMON_48);
G356_SendCommandRepeated(G356_CMD_SET_TELEMETRY_FORMAT, G356_TELEMETRY_QUAT_ONLY_22);
G356_SendCommandRepeated(G356_CMD_SET_TELEMETRY_FIELDS,
    G356_FIELD_ACCEL | G356_FIELD_GYRO | G356_FIELD_QUATERNION);
G356_SendCommandRepeated(G356_CMD_RECOVER_115200, 0);
```

`G356_SendCommandRepeated()` 默认发送一次。旧固件 UART RX FIFO 可能滞留奇数字节尾部；仅兼容旧设备时将重复次数改为 2，间隔 60ms。动作命令可能执行两次，不能盲目重发。

## 数据字段

`G356_Handle_t.data` 里已经是工程单位：

- `accel_x/y/z`：单位 `g`
- `gyro_x/y/z`：单位 `dps`
- `roll/pitch/yaw`：单位 `deg`
- `temp`：单位 `C`
- `raw_accel_*` / `raw_gyro_*`：未量化、未扣校准 offset 的原始浮点六轴数据
- `valid_fields`：当前帧实际包含的数据组位图，使用字段前应先检查对应位

SDK 会自动处理兼容56字节帧的历史 Roll/Pitch 槽位，`data.roll` 和 `data.pitch` 始终表示模块物理 Roll/Pitch；默认48字节扩展帧无需额外映射。
- `has_quaternion`：当前帧是否包含四元数
- `quat_w/x/y/z`：扩展帧中的单位四元数，顺序 WXYZ

## 移植建议

- 第一次调试优先选 UART，接线少，也更容易用 PC 串口工具排查。
- 真实控制项目中，UART 推荐中断或 DMA 接收，不推荐低频主循环直接轮询硬件 FIFO。
- SPI 模式必须一次 CS 周期内连续读满当前格式的完整帧，读完后再释放 CS。不要分段读取同一帧。
- SPI 使用 Mode 0（CPOL=0、CPHA=0）、8 位、MSB first；首次联调请从 2MHz 或更低时钟开始。
- 客户工程里只保留一份 `G356_SDK` 核心代码，不要从多个平台示例里混拷不同版本的 `g356_driver.c/.h`。


## 2026-10-13 发布更新

对应 G356 固件 **1.3.3** 与 JYTech AHRS Studio **1.6.19**（兼容 1.6.4 及以上）。官网：[www.jytecher.com](https://www.jytecher.com)。

- 新设备默认 48 字节常用扩展帧，旧设备升级保留有效配置；恢复波特率后使用 56 字节兼容帧。
- 接收器支持 22/48/56/72 字节预设、自定义字段和 42/68/92 字节采样时间帧。UART 按 Type/Length 识别；SPI 自动读取接口须在同一次 CS 内先读帧头、再读余下字节。
- 模块支持 SPI 应用层配置与查询；各 MCU 工程保留遥测接收演示，双向命令参考 SDK 的 `g356_spi.h` 与 `SPI_Command/spi_app_client.py`。Bootloader 升级仍走 UART。
- 最新解析与数据结构采用 `g356_wire.h`，复制平台驱动时须一起复制；缓冲区使用 `G356_MAX_FRAME_SIZE`（92），普通字段检查 `valid_fields`，时间字段检查 `has_sample_time`。
- 时间格式由上位机“基础配置 → 遥测帧格式”选择；没有独立模式开关。仅含四元数时 Euler/Accel 等字段不存在，不能继续把它们当有效数据。
- 新固件使用单发；旧固件双发仅用于兼容，动作可能执行两次。上位机按设备能力选择单发或双发。
- SPI 新命令首次联调从 100kHz 开始，CS 高电平至少 100µs、CS 拉低后至少 100µs；时间应答读取留至少 1ms。工程原有 1.3125/2MHz 是参考配置，须在客户板上验证。CS 高电平时停止 SCLK。

完整线协议与时间交换：[G356 公开通信协议](../PROTOCOL.md)。移植入口：[G356 SDK](./README.md)。

## 采样时间与 SPI 双向命令

UART 自动识别时间帧 v2；SPI 选择格式后调用 `G356_SetExpectedTelemetryFormat(&g356, G356_TELEMETRY_COMMON_TIME_68)`、`G356_TELEMETRY_FULL_TIME_92` 或 `G356_TELEMETRY_QUAT_TIME_42`。普通格式与自定义字段接口继续可用。

`data.has_sample_time` 为真时，`sample_time_us` 是 uint64 微秒，`sample_sequence` 和 `time_epoch` 是 uint32；`sample_flags` 的 bit1 表示不连续。时间不代表绝对 UTC，需定期 `0x49` 交换建立主控映射。接收器不会自动插值或建立时间映射，业务端须处理重连、基准变化和采样缺失。

有长度的外部缓冲区优先使用 `G356_ValidateFrameSized(frame,size)`，旧无长度 API 要求调用方先收满完整帧。`G356_GetFieldMask(type,length)` 仅适用于普通帧；时间帧的掩码在偏移 22，解析后读取 `data.valid_fields`。

可选头文件 `g356_spi.h` 提供 `G356_SPIClient` 和 `G356_SPIExchange()`，使用 `transfer(context,tx,rx,len)` 完成一次完整 CS 事务、`delay(context,ms)` 实现轮询间隔。无需新增 .c 文件到工程。每个句柄仅允许一个未完成命令，SPI 回调需支持最大 256 字节事务。

```c
#include "g356.h"
#include "g356_spi.h"

G356_SPIClient spi = {context, board_spi_transfer, board_delay, 0};
uint8_t response[240], command[7];
uint16_t response_size;
/* op=0 HELLO，无配置副作用；核对 response 为 G356 + 01 00。 */
int result = G356_SPIExchange(&spi, 0, 0, 0, response, sizeof(response), &response_size);
if (result == 0 && response_size == 6 && memcmp(response, "G356\x01\x00", 6) == 0) {
    G356_BuildFixedCommand(G356_CMD_READ_CONFIG, 0, command);
    result = G356_SPIExchange(&spi, 1, command, sizeof(command), response, sizeof(response), &response_size);
}
```

返回 0 表示命令被接受或查询已生成；配置后仍应回读实际参数，校准完成须另查状态。−4 表示设备可能重启、去重缓存丢失，应确认状态后恢复；超时或重启时不要盲目重复校准/复位。变长命令通过 `G356_BuildVariableCommand()` 构造后封入相同 SPI 接口。

SPI 长度设置与 UART 发送是独立行为：`G356_SetExpectedTelemetryFormat()` 只配置接收器，不下发模块配置。`G356_SendCommand()` 仍通过 UART 发送；SPI 配置必须调用 `G356_SPIExchange()`。
