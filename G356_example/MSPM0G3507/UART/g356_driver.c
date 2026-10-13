#include "g356_driver.h"
#include <string.h>

// ==========================================
// 辅助解析函数
// ==========================================


// 校验一个已经凑满 G356_FRAME_SIZE 字节的窗口：类型/长度/校验和/帧尾
static bool G356_ValidateFrame(const uint8_t *frame_buf)
{
    return G356_WireValidate(frame_buf, G356_WireSize(frame_buf[2], frame_buf[3]));
}

G356_FrameStatus G356_FeedByte(uint8_t byte, uint8_t *out_frame_buf)
{
    // 帧解析状态机：0=等待0xAA, 1=等待0x55(凑帧头), 2=定长收集剩余字节
    // 帧头探测只在状态0/1(空闲态)生效——UART 是连续字节流，没有 SPI 那种片选
    // 信号天然分帧，一旦进入状态2就只管定长收集，不会被payload里偶然出现的
    // 0xAA/0x55 提前打断，避免误同步。
    static uint8_t state = 0;
    static uint8_t buf[G356_MAX_FRAME_SIZE];
    static uint8_t idx = 0;
    static uint8_t expected_size = G356_COMMON_FRAME_SIZE;

    switch (state) {
        case 0:
            if (byte == 0xAA) {
                buf[0] = byte;
                state = 1;
            }
            break;

        case 1:
            if (byte == 0x55) {
                buf[1] = byte;
                idx = 2;
                state = 2;
            } else if (byte != 0xAA) {
                state = 0; // 不是合法帧头，回到空闲态重新搜索
            }
            // byte == 0xAA: 可能是新帧头的开始，停留在状态 1 继续等 0x55
            break;

        case 2:
            buf[idx++] = byte;
            if (idx == 4) {
                expected_size = G356_WireSize(buf[2], buf[3]);
                if (!expected_size) {
                    state = 0;
                    return G356_FRAME_INVALID;
                }
            }
            if (idx >= expected_size) {
                state = 0; // 无论校验是否通过，都回到空闲态准备下一帧
                if (G356_ValidateFrame(buf)) {
                    memcpy(out_frame_buf, buf, expected_size);
                    return G356_FRAME_VALID;
                }
                return G356_FRAME_INVALID;
            }
            break;

        default:
            state = 0;
            break;
    }

    return G356_FRAME_PENDING;
}

void G356_ParseData(const uint8_t *buf, G356_Data_t *data)
{
    if (!buf || !data || !G356_WireValidate(buf, G356_WireSize(buf[2], buf[3]))) return;
    G356_WireParse(buf, data);
}
