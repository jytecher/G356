#ifndef G356_DRIVER_H
#define G356_DRIVER_H

#include <stdint.h>
#include "g356_wire.h"
#include <stdbool.h>

// ==========================================================================
// G356 AHRS Module - SPI Driver (Controller / Master side)
//
// Wiring (G356 module  ->  your MCU's SPI Controller peripheral):
//   G356 VCC   -> 3.3V                  (module power, must be stable)
//   G356 GND   -> GND                   (must share ground with the MCU)
//   G356 CS    -> any GPIO              (manual chip-select, active low)
//   G356 SCLK  -> SPI SCLK              (Mode 0: CPOL=0, CPHA=0)
//   G356 MISO  -> SPI Controller MISO   (G356 -> MCU, telemetry data)
//   G356 MOSI  -> SPI Controller MOSI   (Telemetry-only reads may omit MOSI;
//                                        connect MOSI for SPI commands)
//
// Reference clock: 2 MHz, 8-bit words, MSB first. See ../README.md for the
// full pin table and the 56-byte telemetry frame layout.
//
// Usage in your own project:
//   1. Copy g356_wire.h and g356_driver.h/.c into your project as-is.
//   2. Implement SPI_ReadWriteByte()'s equivalent for your own SPI peripheral
//      if you're not using TI DriverLib, or adjust the SPI_G356_INST /
//      GPIO_CS_* macro names below to match your SysConfig instance names.
//   3. Call G356_ReadFrame() to get one validated 22..92-byte frame, then
//      G356_ParseData() to convert it to engineering units.
// ==========================================================================

#define G356_LEGACY_FRAME_SIZE     56u
#define G356_COMMON_FRAME_SIZE     48u
#define G356_QUATERNION_FRAME_SIZE 72u
#define G356_MAX_FRAME_SIZE G356_WIRE_MAX_SIZE
/* Backward-compatible alias: existing applications remain 56-byte by default. */
#define G356_FRAME_SIZE            G356_LEGACY_FRAME_SIZE

// Raw-to-engineering-unit scale factors for the default sensor configuration
// (Accel +/-16g, Gyro +/-4000dps). If you ever change G356's FSR settings,
// update these to match.
#define G356_ACCEL_LSB_PER_G    (2048.0f)
#define G356_GYRO_LSB_PER_DPS   (8.2f)
#define G356_TEMP_LSB_PER_DEGC  (100.0f)

// Parsed telemetry data, in engineering units.
typedef G356_WireData G356_Data_t;

// Reads one 56-byte SPI frame from the G356 module and validates its header,
// type/length fields, checksum, and tail byte.
// Returns true and fills frame_buf (G356_FRAME_SIZE bytes) on success; returns
// false if the frame failed validation (caller decides whether to retry).
bool G356_ReadPacket(uint8_t *frame_buf);
bool G356_ReadQuaternionPacket(uint8_t *frame_buf);
/* Read current 22..92-byte firmware format. Buffer must hold G356_MAX_FRAME_SIZE bytes. */
bool G356_ReadFrame(uint8_t *frame_buf, uint8_t *frame_size);

// Parses an already-validated G356_FRAME_SIZE-byte buffer (as returned by
// G356_ReadPacket) into engineering units.
void G356_ParseData(const uint8_t *buf, G356_Data_t *data);

#endif /* G356_DRIVER_H */
