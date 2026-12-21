"""Python codec for the Nexus Drive CAN-FD protocol v1 (docs/can-protocol.md).

Mirrors firmware/Core/Src/nexus_can_protocol.c byte for byte, for the main
controller side, bench tools and tests. Run the self-test with:
    python -m unittest nexus_can   (from firmware/tools)
"""
import math
import struct
import unittest
from dataclasses import dataclass, field

MAX_DRIVES = 5
ID_ESTOP = 0x010
ID_SETPOINT = 0x020
ID_STATUS_BASE = 0x100
ID_FAULT_BASE = 0x140
SETPOINT_LEN = 32
STATUS_LEN = 8
FAULT_LEN = 8

STATE_IDLE, STATE_CALIBRATING, STATE_CLOSED_LOOP, STATE_FAULT = range(4)
FLAG_SATURATED, FLAG_WATCHDOG, FLAG_ESTOP, FLAG_DERATED = 1 << 2, 1 << 3, 1 << 4, 1 << 5


@dataclass
class Scale:
    pos_fs_rad: float = math.pi
    vel_fs_rad_s: float = 64.0
    torque_fs_nm: float = 64.0


def to_raw(value, fs):
    """Return (raw int16, saturated). Same rounding and clamping as the C code."""
    x = value * (32767.0 / fs)
    sat = False
    if math.isnan(x):
        return 0, True
    if x >= 32767.0:
        return 32767, x > 32767.0
    if x <= -32767.0:
        return -32767, x < -32767.0
    return int(x + (0.5 if x >= 0 else -0.5)), sat


def from_raw(raw, fs):
    return max(raw, -32767) * (fs / 32767.0)


def pack_setpoint(seq, enable_mask, slots, sc=Scale()):
    """slots: up to 5 (pos_rad, vel_ff_rad_s, torque_ff_nm); missing slots are zero."""
    slots = list(slots) + [(0.0, 0.0, 0.0)] * (MAX_DRIVES - len(slots))
    out = bytearray([seq & 0xFF, enable_mask & 0x1F])
    for pos, vel, tq in slots:
        out += struct.pack("<hhh", to_raw(pos, sc.pos_fs_rad)[0],
                           to_raw(vel, sc.vel_fs_rad_s)[0], to_raw(tq, sc.torque_fs_nm)[0])
    return bytes(out)


def unpack_setpoint_slot(data, slot, sc=Scale()):
    """Return (seq, enabled, (pos, vel_ff, torque_ff))."""
    if len(data) != SETPOINT_LEN or not 0 <= slot < MAX_DRIVES:
        raise ValueError("bad SETPOINT length or slot")
    p, v, t = struct.unpack_from("<hhh", data, 2 + 6 * slot)
    return data[0], bool((data[1] >> slot) & 1), (
        from_raw(p, sc.pos_fs_rad), from_raw(v, sc.vel_fs_rad_s), from_raw(t, sc.torque_fs_nm))


@dataclass
class Status:
    pos_rad: float = 0.0
    vel_rad_s: float = 0.0
    torque_nm: float = 0.0
    state: int = STATE_IDLE
    flags: int = 0
    seq_echo: int = 0


def pack_status(st, sc=Scale()):
    p, s1 = to_raw(st.pos_rad, sc.pos_fs_rad)
    v, s2 = to_raw(st.vel_rad_s, sc.vel_fs_rad_s)
    t, s3 = to_raw(st.torque_nm, sc.torque_fs_nm)
    b6 = (st.state & 0x03) | (st.flags & 0xFC) | (FLAG_SATURATED if (s1 or s2 or s3) else 0)
    return struct.pack("<hhhBB", p, v, t, b6, st.seq_echo & 0xFF)


def unpack_status(data, sc=Scale()):
    if len(data) != STATUS_LEN:
        raise ValueError("bad STATUS length")
    p, v, t, b6, seq = struct.unpack("<hhhBB", data)
    return Status(from_raw(p, sc.pos_fs_rad), from_raw(v, sc.vel_fs_rad_s),
                  from_raw(t, sc.torque_fs_nm), b6 & 0x03, b6 & 0xFC, seq)


def pack_fault(fault_bits, vbus_v, temp_fet_c, temp_motor_c):
    mv10 = vbus_v * 100.0 + 0.5
    v = 0 if not mv10 > 0 else 65535 if mv10 >= 65535 else int(mv10)
    return struct.pack("<IHbb", fault_bits & 0xFFFFFFFF, v, temp_fet_c, temp_motor_c)


def unpack_fault(data):
    if len(data) != FAULT_LEN:
        raise ValueError("bad FAULT length")
    bits, v, tf, tm = struct.unpack("<IHbb", data)
    return bits, v * 0.01, tf, tm


# Golden vectors, also checked by firmware/test/test_can_protocol.c.
GOLDEN_SETPOINT = (7, 0x15, [(1.0, -2.0, 3.5), (-math.pi, 0.0, 64.0), (0.0, 0.0, 0.0),
                             (0.5, 70.0, -100.0), (-0.25, -1.0, -0.001)])
GOLDEN_SETPOINT_HEX = ("0715"
                       "be28" "00fc" "0007"
                       "0180" "0000" "ff7f"
                       "0000" "0000" "0000"
                       "5f14" "ff7f" "0180"
                       "d0f5" "00fe" "ffff")
GOLDEN_STATUS = Status(0.1, -3.0, 12.25, STATE_CLOSED_LOOP, FLAG_DERATED, 0xAB)
GOLDEN_STATUS_HEX = "1304" "00fa" "8018" "22" "ab"
GOLDEN_FAULT = (0x80000005, 50.4, 85, -12)
GOLDEN_FAULT_HEX = "05000080" "b013" "55" "f4"


class SelfTest(unittest.TestCase):
    def test_setpoint_golden(self):
        seq, mask, slots = GOLDEN_SETPOINT
        self.assertEqual(pack_setpoint(seq, mask, slots).hex(), GOLDEN_SETPOINT_HEX)

    def test_setpoint_roundtrip(self):
        seq, mask, slots = GOLDEN_SETPOINT
        data = pack_setpoint(seq, mask, slots)
        self.assertEqual(len(data), SETPOINT_LEN)
        s, en, (p, v, t) = unpack_setpoint_slot(data, 0)
        self.assertEqual((s, en), (7, True))
        self.assertAlmostEqual(p, 1.0, delta=math.pi / 32767)
        self.assertFalse(unpack_setpoint_slot(data, 1)[1])
        _, _, (_, v3, t3) = unpack_setpoint_slot(data, 3)
        self.assertAlmostEqual(v3, 64.0, places=6)    # clamped
        self.assertAlmostEqual(t3, -64.0, places=6)   # clamped

    def test_status_golden(self):
        self.assertEqual(pack_status(GOLDEN_STATUS).hex(), GOLDEN_STATUS_HEX)
        st = unpack_status(bytes.fromhex(GOLDEN_STATUS_HEX))
        self.assertEqual((st.state, st.flags, st.seq_echo), (STATE_CLOSED_LOOP, FLAG_DERATED, 0xAB))
        self.assertAlmostEqual(st.torque_nm, 12.25, delta=64 / 32767)

    def test_status_saturation_flag(self):
        b = pack_status(Status(pos_rad=4.0))
        self.assertTrue(b[6] & FLAG_SATURATED)
        self.assertFalse(pack_status(Status(pos_rad=math.pi))[6] & FLAG_SATURATED)

    def test_fault_golden(self):
        self.assertEqual(pack_fault(*GOLDEN_FAULT).hex(), GOLDEN_FAULT_HEX)
        bits, v, tf, tm = unpack_fault(bytes.fromhex(GOLDEN_FAULT_HEX))
        self.assertEqual((bits, tf, tm), (0x80000005, 85, -12))
        self.assertAlmostEqual(v, 50.4, places=6)

    def test_lengths_rejected(self):
        with self.assertRaises(ValueError):
            unpack_status(b"\0" * 7)
        with self.assertRaises(ValueError):
            unpack_setpoint_slot(b"\0" * 32, 5)


if __name__ == "__main__":
    unittest.main()
