#include "g356_driver.h"
#include <string.h>
#include "ti_msp_dl_config.h"

// ==========================================
// SPI 读写单字节：全双工通信
// ==========================================
static uint8_t SPI_ReadWriteByte(uint8_t tx_data)
{
    // 1. 等待 SPI 发送 FIFO 有空闲空间，防止溢出
    while (DL_SPI_isTXFIFOFull(SPI_G356_INST)) {
        // 忙等待
    }

    // 2. 将数据写入发送 FIFO (如果是纯读取，可写入 0xFF 产生时钟)
    DL_SPI_transmitData8(SPI_G356_INST, tx_data);

    // 3. 等待接收 FIFO 非空，确认硬件已完成这 1 字节的全双工交换
    while (DL_SPI_isRXFIFOEmpty(SPI_G356_INST)) {
        // 忙等待
    }

    // 4. 从接收 FIFO 中读取并返回交换回来的数据
    return DL_SPI_receiveData8(SPI_G356_INST);
}

// ==========================================
// 辅助解析函数
// ==========================================


static bool G356_ReadPacketSized(uint8_t *frame_buf, uint8_t expected_size,
                                 uint8_t *actual_size)
{
    uint8_t frame_size = expected_size;
    int i;

    while (!DL_SPI_isRXFIFOEmpty(SPI_G356_INST)) {
        (void)DL_SPI_receiveData8(SPI_G356_INST);
    }
    DL_GPIO_clearPins(GPIO_CS_PORT, GPIO_CS_CS_PIN_PIN);
    delay_cycles(3200); /* Allow the G356 CS interrupt to load its TX FIFO. */

    if (expected_size == 0u) {
        for (i = 0; i < 4; i++) frame_buf[i] = SPI_ReadWriteByte(0xFF);
        if (frame_buf[0] == 0xAA && frame_buf[1] == 0x55) {
            frame_size = (uint8_t)(frame_buf[3] + 2u);
        }
        if (frame_size < 6u || frame_size > G356_MAX_FRAME_SIZE) {
            /* Drain a complete transfer after a bad header to resynchronize. */
            for (i = 4; i < G356_MAX_FRAME_SIZE; i++) (void)SPI_ReadWriteByte(0xFF);
            DL_GPIO_setPins(GPIO_CS_PORT, GPIO_CS_CS_PIN_PIN);
            return false;
        }
        for (i = 4; i < frame_size; i++) frame_buf[i] = SPI_ReadWriteByte(0xFF);
    } else {
        for (i = 0; i < frame_size; i++) frame_buf[i] = SPI_ReadWriteByte(0xFF);
    }
    delay_cycles(160);
    DL_GPIO_setPins(GPIO_CS_PORT, GPIO_CS_CS_PIN_PIN);

    if (!G356_WireValidate(frame_buf, frame_size)) return false;
    if (actual_size != NULL) *actual_size = frame_size;
    return true;
}

bool G356_ReadPacket(uint8_t *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_LEGACY_FRAME_SIZE, NULL);
}

bool G356_ReadQuaternionPacket(uint8_t *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_QUATERNION_FRAME_SIZE, NULL);
}

bool G356_ReadFrame(uint8_t *frame_buf, uint8_t *frame_size)
{
    return frame_size != NULL && G356_ReadPacketSized(frame_buf, 0u, frame_size);
}

void G356_ParseData(const uint8_t *buf, G356_Data_t *data)
{
    if (!buf || !data || !G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]))) return;
    G356_WireParse(buf, data);
}
