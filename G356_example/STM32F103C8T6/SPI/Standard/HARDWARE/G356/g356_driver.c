#include "g356_driver.h"
#include "spi.h"
#include "delay.h"
#include <string.h>

// ==========================================
// 辅助解析函数
// ==========================================


static u8 G356_SPI2_WaitNotBusy(void)
{
    u32 timeout = 0x10000;

    while (SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY) != RESET) {
        if (--timeout == 0) {
            return 0;
        }
    }
    return 1;
}

static u8 G356_ReadPacketSized(u8 *frame_buf, u8 expected_size, u8 *actual_size)
{
    u8 frame_size = expected_size;
    int i;

    G356_CS_LOW();
    delay_us(100); /* G356 GPIO CS interrupt prepares the TX FIFO. */
    if (expected_size == 0u) {
        for (i = 0; i < 4; i++) frame_buf[i] = SPI2_ReadWriteByte(0xFF);
        if (frame_buf[0] == 0xAA && frame_buf[1] == 0x55) {
            frame_size = (u8)(frame_buf[3] + 2u);
        }
        if (frame_size < 6u || frame_size > G356_MAX_FRAME_SIZE) {
            for (i = 4; i < G356_MAX_FRAME_SIZE; i++) (void)SPI2_ReadWriteByte(0xFF);
            (void)G356_SPI2_WaitNotBusy();
            G356_CS_HIGH();
            return 0;
        }
        for (i = 4; i < frame_size; i++) frame_buf[i] = SPI2_ReadWriteByte(0xFF);
    } else {
        for (i = 0; i < frame_size; i++) frame_buf[i] = SPI2_ReadWriteByte(0xFF);
    }
    if (!G356_SPI2_WaitNotBusy()) {
        G356_CS_HIGH();
        return 0;
    }
    G356_CS_HIGH();
    if (!G356_WireValidate(frame_buf, frame_size)) return 0;
    if (actual_size != 0) *actual_size = frame_size;
    return 1;
}

u8 G356_ReadPacket(u8 *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_LEGACY_FRAME_SIZE, 0);
}

u8 G356_ReadQuaternionPacket(u8 *frame_buf)
{
    return G356_ReadPacketSized(frame_buf, G356_QUATERNION_FRAME_SIZE, 0);
}

u8 G356_ReadFrame(u8 *frame_buf, u8 *frame_size)
{
    return frame_size != 0 && G356_ReadPacketSized(frame_buf, 0u, frame_size);
}

void G356_ParseData(const uint8_t *buf, G356_Data_t *data)
{
    if (!buf || !data || !G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]))) return;
    G356_WireParse(buf, data);
}
