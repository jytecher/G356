#include "g356_driver.h"
#include <string.h>



static uint8_t checksum_ok(const uint8_t *buf)
{
    return G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]));
}

G356_FrameStatus G356_FeedByte(uint8_t byte, uint8_t *frame_buf)
{
    static uint8_t idx = 0;
    static uint8_t expected_size = G356_COMMON_FRAME_SIZE;

    if (idx == 0) {
        if (byte != 0xAA) {
            return G356_FRAME_PENDING;
        }
        frame_buf[idx++] = byte;
        return G356_FRAME_PENDING;
    }

    if (idx == 1) {
        if (byte != 0x55) {
            idx = (byte == 0xAA) ? 1 : 0;
            frame_buf[0] = 0xAA;
            return G356_FRAME_PENDING;
        }
        frame_buf[idx++] = byte;
        return G356_FRAME_PENDING;
    }

    frame_buf[idx++] = byte;

    if (idx == 4u) {
        expected_size = G356_WireSize(frame_buf[2], frame_buf[3]);
                if (!expected_size) {
                    idx = 0;
                    return G356_FRAME_INVALID;
                }
    }

    if (idx >= expected_size) {
        idx = 0;
        return checksum_ok(frame_buf) ? G356_FRAME_VALID : G356_FRAME_INVALID;
    }

    return G356_FRAME_PENDING;
}

uint8_t G356_ParseData(const uint8_t *buf, G356_Data_t *data)
{
    if (!buf || !data || !G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]))) return 0;
    G356_WireParse(buf, data);
    return 1;
}
