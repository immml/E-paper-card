"""Host-side contract tests for the CH32 control-service request policy.
This model does not exercise the compiled MCU or physical I2C peripheral."""
import pathlib
import sys
import unittest
sys.path.insert(0, str(pathlib.Path(__file__).parents[2] / 'ESP32-S3' / 'tests'))
from test_management_protocol import encode, decode

GET_POWER = 0x01
SET_POWER = 0x02
BUTTON_EVENT = 0x10
USB_EVENT = 0x11
OK, BAD_REQUEST, UNAUTHORIZED = 0, 1, 3


def process(command, sequence, payload=b'', *, state=0, percent=77, usb=False, charging=False):
    request = decode(encode(command, sequence, payload))
    command, sequence, payload = request
    body = b''
    status = OK
    if command == GET_POWER and len(payload) == 0:
        body = bytes((state, percent, int(usb), int(charging)))
    elif command == GET_POWER:
        status = BAD_REQUEST
    elif command in (SET_POWER, BUTTON_EVENT, USB_EVENT):
        status = UNAUTHORIZED
    else:
        status = BAD_REQUEST
    return decode(encode(command, sequence, bytes((status,)) + body))


class ControlServiceTests(unittest.TestCase):
    def test_get_power_response_has_status_and_all_fields(self):
        cmd, seq, payload = process(GET_POWER, 8, state=3, percent=42, usb=True, charging=True)
        self.assertEqual((cmd, seq), (GET_POWER, 8))
        self.assertEqual(payload, bytes((OK, 3, 42, 1, 1)))

    def test_malformed_read_and_unknown_command_rejected(self):
        self.assertEqual(process(GET_POWER, 1, b'bad')[2], bytes((BAD_REQUEST,)))
        self.assertEqual(process(0x77, 2)[2], bytes((BAD_REQUEST,)))

    def test_remote_power_and_local_events_are_not_authorized(self):
        for command, payload in ((SET_POWER, b'\x02'), (BUTTON_EVENT, b'\x04'), (USB_EVENT, b'\x01')):
            self.assertEqual(process(command, command, payload)[2], bytes((UNAUTHORIZED,)))

    def test_duplicate_request_replays_cached_response_without_reexecution(self):
        service = PolicyModel()
        self.assertEqual(service.handle(GET_POWER, 9, state=1, percent=50)[2],
                         bytes((OK, 1, 50, 0, 0)))
        calls = service.executions
        self.assertEqual(service.handle(GET_POWER, 9, state=1, percent=50)[2],
                         bytes((OK, 1, 50, 0, 0)))
        self.assertEqual(service.executions, calls)

    def test_same_sequence_with_different_content_is_rejected(self):
        service = PolicyModel()
        service.handle(GET_POWER, 9, state=1, percent=50)
        self.assertEqual(service.handle(SET_POWER, 9, b'\x02')[2], bytes((BAD_REQUEST,)))


class PolicyModel:
    """Mirrors the C fingerprint rule: replay only sequence+command+payload matches."""

    def __init__(self):
        self.cache = None
        self.executions = 0

    def handle(self, command, sequence, payload=b'', **state):
        key = (sequence, command, payload)
        if self.cache and self.cache[0] == key:
            return self.cache[1]
        if self.cache and self.cache[0][0] == sequence:
            return decode(encode(command, sequence, bytes((BAD_REQUEST,))))
        self.executions += 1
        response = process(command, sequence, payload, **state)
        self.cache = (key, response)
        return response


if __name__ == '__main__':
    unittest.main()
