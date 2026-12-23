# G356 SPI 双向命令示例

官网：[www.jytecher.com](https://www.jytecher.com)。对应固件 1.3.3。

本目录提供 Python 参考客户端；MCU C 接口见 `../G356_SDK/g356_spi.h`。无需串口即可查询配置、设备信息及设置参数，固件升级仍通过 UART。

```python
from spi_app_client import G356SPI, fixed_command, variable_command
device = G356SPI(adapter.transfer)  # adapter 由用户实现
device.hello()
info = device.read_device_info()
device.command(fixed_command(0x20, 8))  # 100Hz
config = device.read_config()
state = device.read_state()  # 异步校准状态
```

`adapter.transfer` 每次调用只能对应一次完整 CS 低电平事务，返回等长接收数据。Mode 0、8bit、MSB first；初次使用 100kHz、CS 准备与事务间隔至少 100µs。时间应答准备至少 1ms。CS 高时不要产生 SCLK。旧填充字节遥测读取方式保持可用。

请求含完整 JYSPI 标识、序号、长度和 CRC；READ_REPLY 选择后，下一事务读取完整 256 字节。不允许给命令追加填充字节。主机只发送一条未完成命令，重试须保留同一序号与完全相同内容。重启后去重缓存丢失，不能自动重发动作。

[完整 SPI 协议](PROTOCOL.md) · [遥测与时间交换](../PROTOCOL.md)
