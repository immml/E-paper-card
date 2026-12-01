"""Host-side mirror tests for the pure logic in src/keys.c, src/power_fsm.c and
src/frame.c. These test the host model, not the compiled CH32V003 binary."""
import pathlib
import struct
import unittest

TAP_MAX, SHORT_MAX, INVALID_MAX = 200, 1500, 2000
SOF, VERSION, MAX_PAYLOAD = 0xA5, 1, 64


def classify(ms):
    if ms < TAP_MAX:
        return "tap"
    if ms <= SHORT_MAX:
        return "short"
    if ms <= INVALID_MAX:
        return "invalid"
    return "long"


def crc16(data):
    crc = 0xFFFF
    for value in data:
        crc ^= value
        for _ in range(8):
            crc = ((crc >> 1) ^ 0xA001) if crc & 1 else crc >> 1
    return crc


def encode(command, sequence, payload):
    header = bytes((SOF, VERSION, command, sequence)) + struct.pack("<H", len(payload)) + b"\0"
    return header + payload + struct.pack("<H", crc16(header[1:] + payload))


def decode(data):
    if len(data) < 9 or data[0] != SOF or data[1] != VERSION:
        raise ValueError("header")
    length = struct.unpack_from("<H", data, 4)[0]
    if length > MAX_PAYLOAD or len(data) != 9 + length:
        raise ValueError("length")
    if crc16(data[1:-2]) != struct.unpack_from("<H", data, len(data) - 2)[0]:
        raise ValueError("crc")
    return data[2], data[3], data[7:-2]


class PowerFsm:
    OFF, BOOTING, RUN, SLEEP, RESCUE = range(5)

    def __init__(self, usb):
        self.state, self.kpower_down, self.pending, self.usb = self.OFF, False, False, usb

    def kpower_pressed(self):
        if self.state == self.OFF:
            self.kpower_down = True

    def usb_edge(self, usb):
        inserted = usb and not self.usb
        self.usb = usb
        if not inserted:
            return "none"
        if self.state == self.OFF:
            if self.kpower_down:
                self.pending = True
                return "none"
            self.state = self.BOOTING
            return "enable"
        if self.state == self.SLEEP:
            self.state = self.RUN
            return "wake"
        return "none"

    def release(self, kind):
        if self.state == self.OFF:
            self.kpower_down = False
            if self.pending:
                self.pending = False
                if self.usb:
                    self.state = self.RESCUE
                    return "rescue"
                return "none"
            if kind == "long":
                self.state = self.BOOTING
                return "enable"
            return "battery" if kind == "tap" else "none"
        if self.state == self.RUN:
            if kind == "tap":
                return "home"
            if kind == "short":
                self.state = self.SLEEP
                return "sleep"
            if kind == "long":
                self.state = self.OFF
                return "disable"
        elif self.state == self.SLEEP and kind == "long":
            self.state = self.RUN
            return "wake"
        return "none"


class LogicTests(unittest.TestCase):
    def test_classify_boundaries(self):
        self.assertEqual([classify(v) for v in (0, 199, 200, 1500, 1501, 2000, 2001)],
                         ["tap", "tap", "short", "short", "invalid", "invalid", "long"])

    def test_frame_round_trip_and_errors(self):
        for payload in (b"", bytes(range(64))):
            self.assertEqual(decode(encode(1, 5, payload)), (1, 5, payload))
        frame = bytearray(encode(1, 1, b"x"))
        for index in (0, 1, len(frame) - 1):
            bad = bytearray(frame)
            bad[index] ^= 1
            with self.assertRaises(ValueError):
                decode(bad)

    def test_usb_insert_while_kpower_held_requires_release(self):
        fsm = PowerFsm(False)
        fsm.kpower_pressed()
        self.assertEqual(fsm.usb_edge(True), "none")
        self.assertEqual(fsm.release("long"), "rescue")
        self.assertEqual(fsm.state, PowerFsm.RESCUE)

    def test_usb_unplugged_before_release_consumes_gesture(self):
        fsm = PowerFsm(False)
        fsm.kpower_pressed()
        fsm.usb_edge(True)
        fsm.usb_edge(False)
        self.assertEqual(fsm.release("long"), "none")
        self.assertEqual(fsm.state, PowerFsm.OFF)

    def test_usb_already_present_is_not_a_rescue(self):
        fsm = PowerFsm(True)
        self.assertEqual(fsm.usb_edge(True), "none")
        self.assertEqual(fsm.release("long"), "enable")

    def test_run_and_sleep_transitions(self):
        fsm = PowerFsm(True)
        fsm.state = PowerFsm.RUN
        self.assertEqual(fsm.release("tap"), "home")
        self.assertEqual(fsm.release("short"), "sleep")
        self.assertEqual(fsm.release("long"), "wake")
        self.assertEqual(fsm.release("long"), "disable")
        self.assertEqual(fsm.state, PowerFsm.OFF)


if __name__ == "__main__":
    unittest.main()
