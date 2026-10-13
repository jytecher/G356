#ifndef G356_WIRE_H
#define G356_WIRE_H
/* Portable public telemetry codec. Copies in platform examples are identical. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define G356_WIRE_MAX_SIZE 92u
typedef struct {
    uint8_t valid_fields;
    float accel_x, accel_y, accel_z;
    float gyro_x, gyro_y, gyro_z;
    float roll, pitch, yaw, temp;
    float raw_accel_x, raw_accel_y, raw_accel_z;
    float raw_gyro_x, raw_gyro_y, raw_gyro_z;
    float quat_w, quat_x, quat_y, quat_z;
    bool has_quaternion;
    bool has_sample_time;
    uint8_t sample_flags;
    uint32_t time_epoch, sample_sequence;
    uint64_t sample_time_us;
} G356_WireData;
static inline uint64_t G356_WireLE(const uint8_t *p, uint8_t n) {
    uint64_t v = 0;
    uint8_t i;
    for (i = 0; i < n; ++i) v |= (uint64_t)p[i] << (8u * i);
    return v;
}
static inline uint16_t G356_WireCRC(const uint8_t *p, uint16_t n) {
    uint16_t crc = 0, i;
    uint8_t b;
    for (i = 0; i < n; ++i) {
        crc ^= (uint16_t)p[i] << 8;
        for (b = 0; b < 8; ++b)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0u));
    }
    return crc;
}
static inline uint8_t G356_WireMask(uint8_t type, uint8_t length) {
    if (type == 2 && length == 54) return 0x3f;
    if (type == 3 && length == 70) return 0x7f;
    if (type == 4 && length == 46) return 0x4f;
    if (type == 5 && length == 20) return 0x40;
    return (type & 0x80u) ? (type & 0x7fu) : 0;
}
static inline uint8_t G356_WirePayloadSize(uint8_t mask) {
    static const uint8_t sizes[7] = {6,6,12,2,12,12,16};
    uint8_t i, n = 0;
    for (i = 0; i < 7; ++i) if (mask & (1u << i)) n = (uint8_t)(n + sizes[i]);
    return n;
}
/* Type/Length only: time-frame schema/mask are checked once the frame is complete. */
static inline uint8_t G356_WireSize(uint8_t type, uint8_t length) {
    uint8_t mask = G356_WireMask(type, length);
    if (type == 8) return (length >= 26u && length <= 90u) ? (uint8_t)(length + 2u) : 0;
    return mask && length == G356_WirePayloadSize(mask) + 4u ? (uint8_t)(length + 2u) : 0;
}
/* Caller must supply exactly n accessible bytes. */
static inline bool G356_WireValidate(const uint8_t *p, uint16_t n) {
    uint16_t i;
    uint8_t sum = 0;
    if (!p || n < 6 || n > G356_WIRE_MAX_SIZE || p[0] != 0xaa || p[1] != 0x55 ||
        G356_WireSize(p[2], p[3]) != n || p[n-1] != 0x5a) return false;
    if (p[2] == 8) {
        if (n < 28 || p[4] != 2 || !(p[5] & 1) || !p[22] || (p[22] & 0x80u) ||
            n != 26u + G356_WirePayloadSize(p[22])) return false;
        return G356_WireCRC(p + 2, (uint16_t)(n - 5u)) == G356_WireLE(p + n - 3, 2);
    }
    for (i = 2; i < n - 2; ++i) sum = (uint8_t)(sum + p[i]);
    return sum == p[n-2];
}
static inline float G356_WireFloat(const uint8_t *p) {
    uint32_t bits = (uint32_t)G356_WireLE(p, 4);
    float v;
    memcpy(&v, &bits, 4);
    return v;
}
static inline void G356_WireParse(const uint8_t *p, G356_WireData *d) {
    uint8_t mask, offset = 4;
    memset(d, 0, sizeof(*d));
    d->quat_w = 1.0f;
    mask = G356_WireMask(p[2], p[3]);
    if (p[2] == 8) {
        mask = p[22]; offset = 23;
        d->has_sample_time = true; d->sample_flags = p[5];
        d->time_epoch = (uint32_t)G356_WireLE(p+6,4);
        d->sample_sequence = (uint32_t)G356_WireLE(p+10,4);
        d->sample_time_us = G356_WireLE(p+14,8);
    }
    d->valid_fields = mask;
#define G356_I16(field, scale) do { d->field = (float)(int16_t)G356_WireLE(p+offset,2) / (scale); offset += 2; } while (0)
#define G356_F32(field) do { d->field = G356_WireFloat(p+offset); offset += 4; } while (0)
    if (mask & 1) { G356_I16(accel_x,2048.0f); G356_I16(accel_y,2048.0f); G356_I16(accel_z,2048.0f); }
    if (mask & 2) { G356_I16(gyro_x,8.2f); G356_I16(gyro_y,8.2f); G356_I16(gyro_z,8.2f); }
    if (mask & 4) {
        G356_F32(roll); G356_F32(pitch); G356_F32(yaw);
        if (p[2] == 2) { float t = d->roll; d->roll = d->pitch; d->pitch = t; }
    }
    if (mask & 8) { G356_I16(temp,100.0f); }
    if (mask & 16) { G356_F32(raw_accel_x); G356_F32(raw_accel_y); G356_F32(raw_accel_z); }
    if (mask & 32) { G356_F32(raw_gyro_x); G356_F32(raw_gyro_y); G356_F32(raw_gyro_z); }
    if (mask & 64) { G356_F32(quat_w); G356_F32(quat_x); G356_F32(quat_y); G356_F32(quat_z); d->has_quaternion = true; }
#undef G356_I16
#undef G356_F32
}
#endif
