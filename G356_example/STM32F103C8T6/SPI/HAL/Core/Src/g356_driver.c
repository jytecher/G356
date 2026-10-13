#include "g356_driver.h"
#include <string.h>
#include "main.h"
#include "spi.h"

// ==========================================
// 辅助解析函数
// ==========================================


static bool G356_ReadPacketSized(uint8_t *frame_buf, uint16_t expected_size,
                                 uint16_t *actual_size)
{
    uint8_t tx_dummy[G356_MAX_FRAME_SIZE];
    uint16_t frame_size = expected_size;
    HAL_StatusTypeDef status;
    memset(tx_dummy, 0xFF, sizeof(tx_dummy));

    // 1. 拉低片选信号 (CS Pin)，开始 SPI 事务
    HAL_GPIO_WritePin(GPIO_CS_GPIO_Port, GPIO_CS_Pin, GPIO_PIN_RESET);

    // 2. G356 使用 GPIO 中断检测 CS；等待其完成帧快照和 TX FIFO 预装载。
    // HAL_Delay(2) 在任意 SysTick 相位下都能保证至少 1 ms 的准备时间。
    HAL_Delay(2);

    // 3. 自动模式先读取 4 字节帧头，再按 Length 读取余下字节；CS 始终保持低电平。
    if (expected_size == 0u) {
        status = HAL_SPI_TransmitReceive(&hspi2, tx_dummy, frame_buf, 4, 100);
        if (status == HAL_OK && frame_buf[0] == 0xAA && frame_buf[1] == 0x55) {
            frame_size = (uint16_t)frame_buf[3] + 2u;
            if (frame_size < 6u || frame_size > G356_MAX_FRAME_SIZE) {
                status = HAL_ERROR;
            } else {
                status = HAL_SPI_TransmitReceive(&hspi2, tx_dummy + 4,
                                                 frame_buf + 4, frame_size - 4u, 100);
            }
        }
        if (status == HAL_OK && (frame_buf[0] != 0xAA || frame_buf[1] != 0x55)) {
            status = HAL_ERROR;
        }
        if (status == HAL_ERROR) {
            // 帧头错位时继续给时钟，清空本次事务的余字节，下一次 CS 从帧头重试。
            (void)HAL_SPI_TransmitReceive(&hspi2, tx_dummy + 4, frame_buf + 4,
                                          G356_MAX_FRAME_SIZE - 4u, 100);
        }
    } else {
        status = HAL_SPI_TransmitReceive(&hspi2, tx_dummy, frame_buf, frame_size, 100);
    }

    // 4. 短暂延时，确保最后一个字节的所有 SCLK 时钟沿完全就绪后，再释放片选
    for (volatile int i = 0; i < 50; i++) { __NOP(); }

    // 拉高片选信号 (CS Pin)，结束 SPI 事务
    HAL_GPIO_WritePin(GPIO_CS_GPIO_Port, GPIO_CS_Pin, GPIO_PIN_SET);

    if (status != HAL_OK || frame_size < 6u) {
        return false;
    }

    // 5. 校验数据帧头 (Header)
    if (!G356_WireValidate(frame_buf, frame_size)) return false;
    if (actual_size != NULL) {
        *actual_size = frame_size;
    }
    return true; // 校验通过，数据包有效
}

bool G356_ReadPacket(uint8_t *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_LEGACY_FRAME_SIZE, NULL);
}

bool G356_ReadQuaternionPacket(uint8_t *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_QUATERNION_FRAME_SIZE, NULL);
}

bool G356_ReadFrame(uint8_t *frame_buf, uint16_t *frame_size)
{
    if (frame_size == NULL) {
        return false;
    }
    return G356_ReadPacketSized(frame_buf, 0u, frame_size);
}

void G356_ParseData(const uint8_t *buf, G356_Data_t *data)
{
    if (!buf || !data || !G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]))) return;
    G356_WireParse(buf, data);
}
