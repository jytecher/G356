# PC UART Monitor

这个小工具用于在电脑上快速验证 G356 UART 输出。它会在串口字节流中搜索 `AA 55` 帧头，自动校验56/48/72/22字节预设及自定义数据组动态帧，并打印当前帧实际包含的数据和帧率；未发送的字段显示 `--`。

工具会自动兼容56字节旧帧的历史 Roll/Pitch 槽位，终端打印的名称始终对应模块物理 Roll/Pitch。

## 使用方法

```powershell
python -m pip install pyserial
python g356_uart_monitor.py COM5
```

可选参数：

```powershell
python g356_uart_monitor.py COM5 --baud 115200 --print-every 10
```

如果不知道串口号：

```powershell
python g356_uart_monitor.py --list
```

## 适用场景

- 客户刚拿到模块，先确认供电、线序、波特率都正确。
- MCU 工程暂时没跑通时，用 PC 把模块本身排除掉。
- 采集少量文本数据给技术支持定位问题。



## 2026-10-13 发布更新

对应 G356 固件 **1.3.3** 与 JYTech AHRS Studio **1.6.19**（兼容 1.6.4 及以上）。官网：[www.jytecher.com](https://www.jytecher.com)。

- 新设备默认 48 字节常用扩展帧，旧设备升级保留有效配置；恢复波特率后使用 56 字节兼容帧。
- 接收器支持 22/48/56/72 字节预设、自定义字段和 42/68/92 字节采样时间帧。UART 按 Type/Length 识别；SPI 自动读取接口须在同一次 CS 内先读帧头、再读余下字节。
- 模块支持 SPI 应用层配置与查询；各 MCU 工程保留遥测接收演示，双向命令参考 SDK 的 `g356_spi.h` 与 `SPI_Command/spi_app_client.py`。Bootloader 升级仍走 UART。
- 最新解析与数据结构采用 `g356_wire.h`，复制平台驱动时须一起复制；缓冲区使用 `G356_MAX_FRAME_SIZE`（92），普通字段检查 `valid_fields`，时间字段检查 `has_sample_time`。
- 时间格式由上位机“基础配置 → 遥测帧格式”选择；没有独立模式开关。仅含四元数时 Euler/Accel 等字段不存在，不能继续把它们当有效数据。
- 新固件使用单发；旧固件双发仅用于兼容，动作可能执行两次。上位机按设备能力选择单发或双发。
- SPI 新命令首次联调从 100kHz 开始，CS 高电平至少 100µs、CS 拉低后至少 100µs；时间应答读取留至少 1ms。工程原有 1.3125/2MHz 是参考配置，须在客户板上验证。CS 高电平时停止 SCLK。

完整线协议与时间交换：[G356 公开通信协议](../PROTOCOL.md)。移植入口：[G356 SDK](../G356_SDK/README.md)。
