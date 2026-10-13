"""G356 SPI application client; caller provides transfer(bytes) -> bytes.

One transfer means one CS-low interval. The adapter must implement Mode 0,
CS setup/hold/gap and safe clock speed described in docs/spi_application_protocol.md.
No hardware is accessed by importing this module.
"""
import struct
import time


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ (0x1021 if crc & 0x8000 else 0)) & 0xFFFF
    return crc


def fixed_command(opcode, parameter=0):
    body = bytes((opcode, parameter))
    return b'\xaa\xaf' + body + struct.pack('<H', crc16(body)) + b'\x5a'


def variable_command(opcode, payload):
    if len(payload) > 32:
        raise ValueError('UART-format command payload exceeds 32 bytes')
    body = bytes((opcode, len(payload))) + bytes(payload)
    return b'\xaa\xae' + body + struct.pack('<H', crc16(body)) + b'\x5a'


class G356SPI:
    def __init__(self, transfer):
        self.transfer = transfer
        self.sequence = 0

    def _next_sequence(self):
        self.sequence = (self.sequence + 1) & 0xFFFF
        return self.sequence

    def _request(self, operation, sequence, payload=b''):
        if len(payload) > 39:
            raise ValueError('SPI command exceeds 39 bytes')
        body = b'JYSPI\x01' + struct.pack('<BHB', operation, sequence, len(payload)) + bytes(payload)
        return body + struct.pack('<H', crc16(body))

    def read_reply(self):
        self.transfer(self._request(2, 0))
        reply = bytes(self.transfer(bytes(256)))
        if len(reply) != 256 or reply[:5] != b'JYRP\x01':
            raise ValueError('Invalid SPI reply header/length')
        status, sequence, length = struct.unpack_from('<BHH', reply, 5)
        if length > 240 or struct.unpack_from('<H', reply, 10 + length)[0] != crc16(reply[:10 + length]):
            raise ValueError('Invalid SPI reply payload length/CRC')
        return status, sequence, reply[10:10 + length]

    def exchange(self, operation, payload=b'', timeout=2.0, interval=0.01):
        sequence = self._next_sequence()
        request = self._request(operation, sequence, payload)
        self.transfer(request)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            time.sleep(interval)
            try:
                status, received_sequence, response = self.read_reply()
            except ValueError:
                continue  # Re-select the cached response after a corrupt/short read.
            if status == 1:
                continue
            if status == 4 and operation == 1:
                # A restart loses the deduplication cache. Repeating an action here
                # could calibrate/reset twice, so leave recovery to the caller.
                raise RuntimeError('No cached reply; device may have restarted. Confirm state before retrying')
            if received_sequence != sequence or status == 4:
                # Retry exactly the same request; COMMAND deduplicates only the last sequence.
                # HELLO itself has no configuration/calibration side effects.
                self.transfer(request)
                continue
            if status != 0:
                raise RuntimeError(f'G356 rejected request: status={status}, sequence={sequence}')
            return response
        raise TimeoutError(f'G356 response timeout, sequence={sequence}; device may have rebooted')

    def hello(self):
        identity = self.exchange(0)
        if identity != b'G356\x01\x00':
            raise RuntimeError('Unexpected G356 SPI protocol identity')
        return identity

    def command(self, uart_frame, **kwargs):
        return self.exchange(1, bytes(uart_frame), **kwargs)

    def read_config(self):
        return self.command(fixed_command(0x1D))

    def read_device_info(self):
        return self.command(fixed_command(0x1F))

    def read_state(self):
        sequence = self._next_sequence()
        self.transfer(self._request(3, sequence))
        reply = bytes(self.transfer(bytes(256)))
        if len(reply) != 256 or reply[:5] != b'JYRP\x01':
            raise ValueError('Invalid SPI state header/length')
        status, received, length = struct.unpack_from('<BHH', reply, 5)
        if received != sequence or status not in (0, 1) or length != 24:
            raise ValueError('Invalid SPI state response')
        if struct.unpack_from('<H', reply, 34)[0] != crc16(reply[:34]):
            raise ValueError('Invalid SPI state CRC')
        state = reply[10:34]
        if state[0] != 1:
            raise ValueError('Unsupported SPI state schema')
        gyro_count, wait, samples, accel_count = struct.unpack_from('<IIII', state, 8)
        return dict(command_busy=status == 1, gyro_calibrated=bool(state[1] & 1),
                    gyro_compensation_enabled=bool(state[1] & 2), accel_calibrating=bool(state[1] & 4),
                    comm_mode=state[2], telemetry_format=state[3], baud_code=state[4],
                    odr_divider=state[5], gyro_count=gyro_count, gyro_wait_samples=wait,
                    gyro_samples=samples, accel_count=accel_count)


# Usage with an adapter that already controls CS and timing:
# device = G356SPI(adapter.transfer)
# device.hello()
# info = device.read_device_info()
# device.command(fixed_command(0x20, 8))  # 800Hz / 8 = 100Hz telemetry.
# device.command(variable_command(0x34, struct.pack('<ff', 0.5, 0.01)))
# actual_config = device.read_config()
