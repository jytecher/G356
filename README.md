# G356 6-Axis AHRS Gyroscope Module / Jytecher（原JYTech）G356 六轴 AHRS 陀螺仪模块

[中文](#中文说明) | [English](#english)

## 中文说明

> **关于我们**：本项目由 **深圳市龙岗区矩誉科技工作室 — Jytecher（原JYTech）** 自主研发与维护，专注高精度 MEMS 陀螺仪与惯性导航（IMU / AHRS）模块研发。
> - **官方网站**：[https://www.jytecher.com](https://www.jytecher.com)（最新产品手册、SDK 与上位机发布）
> - **QQ 技术交流群**：`1047015163`（工程师在线答疑、群文件资料下载、电赛与项目交流）
> - **官方淘宝购买**：淘宝搜索 **`JYTech`**

---

## 产品简介

**G356** 是 **Jytecher（原JYTech）** 自主研发的高精度六轴 AHRS 姿态/陀螺仪模块，板载 TDK InvenSense ICM-45686 六轴惯性传感器与独立 MCU 姿态解算固件，可通过 **UART** 或 **SPI** 实时输出三轴加速度、三轴角速度、融合欧拉角（Roll / Pitch / Yaw）、片上温度以及原始惯性数据，并支持 SPI/UART 双向命令配置、多从机共享总线与时间同步。

本仓库同步提供 G356 最新用户手册、跨平台 C/Python SDK 与 MCU 示例工程、**JYTech AHRS Studio** 上位机安装包、通讯协议文档、固件包及立创 EDA 封装，方便开发者快速评估模块并将驱动移植到产品中。

## 仓库内容

| 路径 | 说明 |
| --- | --- |
| [`JYTech_G356_六轴姿态模块用户手册_V1.4.pdf`](JYTech_G356_%E5%85%AD%E8%BD%B4%E5%A7%BF%E6%80%81%E6%A8%A1%E5%9D%97%E7%94%A8%E6%88%B7%E6%89%8B%E5%86%8C_V1.4.pdf) | **最新 V1.4 用户手册（推荐）**：补充多从机共享总线、片选时序、量程自描述帧及接收处理说明 |
| [`G356_example/`](G356_example/) | 最新跨平台 C SDK（`G356_SDK`）、12 个 MCU 接收示例、SPI 双向命令客户端与 PC UART 监视工具 |
| [`Tools/JYTechAhrsStudio_v1.6.19_Setup.exe`](Tools/JYTechAhrsStudio_v1.6.19_Setup.exe) | **最新 JYTech AHRS Studio v1.6.19 上位机安装包**（Windows） |
| [`Tools/JYTech_AHRS_Studio_通讯协议_V1.2.pdf`](Tools/JYTech_AHRS_Studio_%E9%80%9A%E8%AE%AF%E5%8D%8F%E8%AE%AE_V1.2.pdf) | **最新 V1.2 上位机通讯协议文档** |
| [`Firmware/`](Firmware/) | G356 OTA 升级固件包（含 `G356_FW_v1.3.3.jyfwe` 与 manifest） |
| [`器件与封装/`](%E5%99%A8%E4%BB%B6%E4%B8%8E%E5%B0%81%E8%A3%85/) | 立创 EDA 器件库与封装导入说明 |
| [`最新发布资料.md`](%E6%9C%80%E6%96%B0%E5%8F%91%E5%B8%83%E8%B5%84%E6%96%99.md) | 全部历史与最新文件下载索引 |

## 已提供的示例工程与 SDK（`G356_example/`）

| 平台 / 组件 | 通讯方式 | 工程类型 / 说明 |
| --- | --- | --- |
| `G356_SDK/` | UART / SPI | 平台无关 C SDK，支持时间帧 v2（48/56/62/68/92 字节）、双向命令与自定义数据组 |
| `MSPM0G3507` | SPI / UART | TI CCS / DriverLib |
| `MSPM0G3519` | SPI / UART | TI CCS / DriverLib |
| `STM32F103C8T6` | SPI / UART | STM32 HAL、STM32 Standard Peripheral Library（Keil MDK） |
| `STM32F407VET6` | SPI / UART | STM32Cube HAL、STM32 Standard Peripheral Library（Keil MDK） |
| `SPI_Command/` | SPI | C / Python SPI 双向请求应答协议、时间交换与多模块插值示例 |
| `PC_UART_Monitor/` | UART | Python 实时串口监视器 |

每个子目录下均附带独立 `README.md`，包含引脚接线、工程导入与代码移植说明，建议优先查阅 [`G356_example/QUICK_START.md`](G356_example/QUICK_START.md) 与 [`G356_example/PROTOCOL.md`](G356_example/PROTOCOL.md)。

## 快速开始

1. 先阅读最新用户手册 [`JYTech_G356_六轴姿态模块用户手册_V1.4.pdf`](JYTech_G356_%E5%85%AD%E8%BD%B4%E5%A7%BF%E6%80%81%E6%A8%A1%E5%9D%97%E7%94%A8%E6%88%B7%E6%89%8B%E5%86%8C_V1.4.pdf) 了解供电（`3.3 V ~ 12 V`，支持 `-20 V` 防反接，IO 逻辑 `3.3 V`）与引脚定义。
2. Windows 评估用户直接安装 [`Tools/JYTechAhrsStudio_v1.6.19_Setup.exe`](Tools/JYTechAhrsStudio_v1.6.19_Setup.exe)，使用 **JYTech AHRS Studio** 实时查看姿态、波形、配置输出速率及录制 CSV。
3. 嵌入式二次开发请进入 [`G356_example/`](G356_example/) 选择对应 MCU 工程或直接集成 `G356_SDK/`。

## 技术支持与商务合作

- **研发单位**：深圳市龙岗区矩誉科技工作室（Jytecher，原JYTech）
- **官方网站**：[https://www.jytecher.com](https://www.jytecher.com)
- **QQ 技术交流群**：`1047015163`
- **淘宝官方店铺**：淘宝搜索 **`JYTech`**
- **仓库镜像**：[GitHub](https://github.com/jytecher/G356) ｜ [Gitee](https://gitee.com/jytecher/g356)

---

## English

### About Jytecher (formerly JYTech)

Developed and maintained by **Shenzhen Longgang Juyu Technology Studio — Jytecher (formerly JYTech)**, specializing in high-precision MEMS gyroscopes and inertial navigation (IMU / AHRS) modules.

- **Official Website**: [https://www.jytecher.com](https://www.jytecher.com)
- **QQ Technical Support Group**: `1047015163`
- **Official Taobao Store**: Search **`JYTech`** on Taobao

### Overview

**G356** is a 6-axis AHRS gyroscope module developed by **Jytecher (formerly JYTech)**. It integrates a TDK InvenSense ICM-45686 6-axis IMU and onboard attitude-fusion firmware, streaming acceleration, angular rate, Euler angles (Roll / Pitch / Yaw), temperature, and raw inertial data over **UART** or **SPI**, with bidirectional configuration commands and multi-slave bus support.

### Repository Highlights

| Path | Description |
| --- | --- |
| [`JYTech_G356_六轴姿态模块用户手册_V1.4.pdf`](JYTech_G356_%E5%85%AD%E8%BD%B4%E5%A7%BF%E6%80%81%E6%A8%A1%E5%9D%97%E7%94%A8%E6%88%B7%E6%89%8B%E5%86%8C_V1.4.pdf) | Latest V1.4 User Manual (multi-slave SPI timing, self-describing range frames, protocol spec) |
| [`G356_example/`](G356_example/) | Platform-independent C SDK (`G356_SDK`), 12 MCU receiver projects (STM32 / MSPM0), Python SPI/UART tools |
| [`Tools/JYTechAhrsStudio_v1.6.19_Setup.exe`](Tools/JYTechAhrsStudio_v1.6.19_Setup.exe) | Latest **JYTech AHRS Studio v1.6.19** Windows installer |
| [`Tools/JYTech_AHRS_Studio_通讯协议_V1.2.pdf`](Tools/JYTech_AHRS_Studio_%E9%80%9A%E8%AE%AF%E5%8D%8F%E8%AE%AE_V1.2.pdf) | Latest V1.2 host communication protocol specification |
| [`Firmware/`](Firmware/) | G356 OTA firmware packages (`G356_FW_v1.3.3.jyfwe` + manifest) |
| [`器件与封装/`](%E5%99%A8%E4%BB%B6%E4%B8%8E%E5%B0%81%E8%A3%85/) | EasyEDA / LCSC component symbol & footprint library |

### Notes

- Supply input `VIN` supports `3.3 V ~ 12 V` (recommended `5 V`) with `-20 V` reverse-polarity protection; digital IO logic is `3.3 V` only.
- All multi-byte integers and floating-point fields in the telemetry protocol are little-endian.
- Third-party MCU vendor libraries included in example projects remain subject to their respective original licenses.
