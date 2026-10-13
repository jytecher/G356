#include "g356.h"

#include <string.h>

#include "g356_port.h"

void G356_Init(G356_Handle_t *dev)
{
    if (dev == 0) {
        return;
    }

    memset(dev, 0, sizeof(*dev));
    dev->expected_frame_size = G356_COMMON_FRAME_SIZE;
}

void G356_SetExpectedTelemetryFormat(G356_Handle_t *dev, G356_TelemetryFormat_t format)
{
    if (dev == 0) return;
    switch (format) {
        case G356_TELEMETRY_COMMON_TIME_68: dev->expected_frame_size = 68u; break;
        case G356_TELEMETRY_FULL_TIME_92: dev->expected_frame_size = 92u; break;
        case G356_TELEMETRY_QUAT_TIME_42: dev->expected_frame_size = 42u; break;
        case G356_TELEMETRY_QUATERNION_72: dev->expected_frame_size = G356_QUATERNION_FRAME_SIZE; break;
        case G356_TELEMETRY_COMMON_48: dev->expected_frame_size = G356_COMMON_FRAME_SIZE; break;
        case G356_TELEMETRY_QUAT_ONLY_22: dev->expected_frame_size = G356_QUAT_ONLY_FRAME_SIZE; break;
        default: dev->expected_frame_size = G356_LEGACY_FRAME_SIZE; break;
    }
}

void G356_SetExpectedTelemetryFields(G356_Handle_t *dev, uint8_t field_mask)
{
    uint8_t i;
    uint8_t size = 6u;
    static const uint8_t field_sizes[7] = {6u, 6u, 12u, 2u, 12u, 12u, 16u};
    if (dev == 0 || (field_mask & G356_FIELD_ALL) == 0u) return;
    field_mask &= G356_FIELD_ALL;
    for (i = 0; i < 7u; i++) {
        if ((field_mask & (1u << i)) != 0u) size = (uint8_t)(size + field_sizes[i]);
    }
    dev->expected_frame_size = size;
}

uint8_t G356_GetFieldMask(uint8_t type, uint8_t length)
{
    return G356_WireMask(type, length);
}

uint8_t G356_GetFrameSize(uint8_t type, uint8_t length)
{
    return G356_WireSize(type, length);
}

bool G356_ValidateFrame(const uint8_t *frame)
{
    return frame && G356_WireValidate(frame, G356_WireSize(frame[2], frame[3]));
}

void G356_ParseFrame(const uint8_t *frame, G356_Data_t *data)
{
    if (data && G356_ValidateFrame(frame)) G356_WireParse(frame, data);
}

G356_Result_t G356_FeedByte(G356_Handle_t *dev, uint8_t byte)
{
    if (dev == 0) {
        return G356_RESULT_PORT_ERROR;
    }

    switch (dev->parser_state) {
        case 0:
            if (byte == G356_FRAME_HEADER0) {
                dev->parser_buf[0] = byte;
                dev->parser_state = 1;
            }
            break;

        case 1:
            if (byte == G356_FRAME_HEADER1) {
                dev->parser_buf[1] = byte;
                dev->parser_index = 2;
                dev->parser_state = 2;
            } else if (byte == G356_FRAME_HEADER0) {
                dev->parser_buf[0] = byte;
            } else {
                dev->parser_state = 0;
            }
            break;

        case 2:
            dev->parser_buf[dev->parser_index++] = byte;
            if (dev->parser_index == 4u) {
                dev->expected_frame_size = G356_GetFrameSize(dev->parser_buf[2], dev->parser_buf[3]);
                if (dev->expected_frame_size == 0u) {
                    dev->parser_state = 0;
                    dev->parser_index = 0;
                    dev->invalid_count++;
                    return G356_RESULT_BAD_FRAME;
                }
            }
            if (dev->parser_index >= dev->expected_frame_size) {
                dev->parser_state = 0;
                dev->parser_index = 0;

                if (G356_ValidateFrame(dev->parser_buf)) {
                    memcpy(dev->frame, dev->parser_buf, dev->expected_frame_size);
                    G356_ParseFrame(dev->frame, &dev->data);
                    dev->valid_count++;
                    return G356_RESULT_OK;
                }

                dev->invalid_count++;
                return G356_RESULT_BAD_FRAME;
            }
            break;

        default:
            dev->parser_state = 0;
            dev->parser_index = 0;
            break;
    }

    return G356_RESULT_NONE;
}

G356_Result_t G356_Update(G356_Handle_t *dev)
{
    if (!dev) return G356_RESULT_PORT_ERROR;
#if G356_USE_UART
    uint16_t count;
    uint8_t byte;

    for (count = 0; count < G356_UART_MAX_BYTES_PER_UPDATE; count++) {
        int ret = G356_PortUartReadByte(&byte);
        G356_Result_t result;

        if (ret < 0) {
            return G356_RESULT_PORT_ERROR;
        }
        if (ret == 0) {
            break;
        }

        result = G356_FeedByte(dev, byte);
        if (result == G356_RESULT_OK || result == G356_RESULT_BAD_FRAME) {
            return result;
        }
    }
#endif

#if G356_USE_SPI
    if (dev == 0) {
        return G356_RESULT_PORT_ERROR;
    }
    if (G356_PortSpiReadFrame(dev->frame, dev->expected_frame_size) < 0) {
        return G356_RESULT_PORT_ERROR;
    }
    if (G356_WireValidate(dev->frame, dev->expected_frame_size)) {
        G356_ParseFrame(dev->frame, &dev->data);
        dev->valid_count++;
        return G356_RESULT_OK;
    }
    dev->invalid_count++;
    return G356_RESULT_BAD_FRAME;
#endif

    return G356_RESULT_NONE;
}

uint16_t G356_Crc16Xmodem(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0x0000u;
    uint16_t i;

    for (i = 0; i < len; i++) {
        uint8_t bit;
        crc ^= (uint16_t)data[i] << 8;
        for (bit = 0; bit < 8u; bit++) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }

    return crc;
}

void G356_BuildFixedCommand(uint8_t cmd, uint8_t param, uint8_t out_cmd[G356_FIXED_CMD_SIZE])
{
    uint8_t crc_input[2];
    uint16_t crc;

    if (out_cmd == 0) {
        return;
    }

    crc_input[0] = cmd;
    crc_input[1] = param;
    crc = G356_Crc16Xmodem(crc_input, 2);

    out_cmd[0] = 0xAAu;
    out_cmd[1] = 0xAFu;
    out_cmd[2] = cmd;
    out_cmd[3] = param;
    out_cmd[4] = (uint8_t)(crc & 0xFFu);
    out_cmd[5] = (uint8_t)(crc >> 8);
    out_cmd[6] = 0x5Au;
}

#if G356_ENABLE_DOWNLINK
G356_Result_t G356_SendCommand(uint8_t cmd, uint8_t param)
{
    uint8_t packet[G356_FIXED_CMD_SIZE];

    G356_BuildFixedCommand(cmd, param, packet);
    if (G356_PortUartWrite(packet, G356_FIXED_CMD_SIZE) < 0) {
        return G356_RESULT_PORT_ERROR;
    }

    return G356_RESULT_OK;
}

G356_Result_t G356_SendCommandRepeated(uint8_t cmd, uint8_t param)
{
    uint8_t i;

    for (i = 0; i < G356_COMMAND_REPEAT_COUNT; i++) {
        G356_Result_t result = G356_SendCommand(cmd, param);
        if (result != G356_RESULT_OK) {
            return result;
        }
        if ((i + 1u) < G356_COMMAND_REPEAT_COUNT) {
            G356_PortDelayMs(G356_COMMAND_REPEAT_DELAY_MS);
        }
    }

    return G356_RESULT_OK;
}
#endif

bool G356_ValidateFrameSized(const uint8_t *frame, uint16_t size) {
    return G356_WireValidate(frame, size);
}
uint16_t G356_BuildVariableCommand(uint8_t cmd, const uint8_t *payload, uint8_t len, uint8_t *out, uint16_t capacity) {
    uint16_t crc;
    if (!out || len > 32u || (len && !payload) || capacity < (uint16_t)(len + 7u)) return 0;
    out[0]=0xaa; out[1]=0xae; out[2]=cmd; out[3]=len;
    if (len) memcpy(out+4,payload,len);
    crc=G356_WireCRC(out+2,(uint16_t)(len+2u));
    out[4+len]=(uint8_t)crc; out[5+len]=(uint8_t)(crc>>8); out[6+len]=0x5a;
    return (uint16_t)(len+7u);
}
