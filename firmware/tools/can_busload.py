"""CAN-FD bus-load model for the Nexus Drive protocol (docs/can-protocol.md).

Counts the bits of each frame: CAN-FD, 11-bit ID, bit-rate switching (BRS).
Arbitration, ACK, EOF and the inter-frame space run at the nominal rate; the
rest of the frame at the data rate. Stuff bits: worst case (one every 4 bits)
by default, or "typical" (one every 10 bits) with --typical.

Usage:
    python can_busload.py                 # the table in docs/can-protocol.md
    python can_busload.py --drives 5 --data-rate 5e6
"""
import argparse
import math

FD_LENGTHS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64]


def fd_length(nbytes):
    """Smallest CAN-FD payload length that holds nbytes."""
    return next(n for n in FD_LENGTHS if n >= nbytes)


def fd_frame_us(nbytes, data_rate=2.5e6, nominal_rate=1e6, worst=True):
    """Time on the bus for one CAN-FD BRS frame with an 11-bit ID, in µs."""
    if nbytes > 64:
        return (fd_frame_us(64, data_rate, nominal_rate, worst)
                + fd_frame_us(nbytes - 64, data_rate, nominal_rate, worst))
    n = fd_length(nbytes)
    k = 4 if worst else 10
    arb = 1 + 11 + 1 + 1 + 1 + 1 + 1      # SOF, ID, RRS, IDE, FDF, res, BRS
    tail = 1 + 1 + 7 + 3                  # ACK slot, ACK delimiter, EOF, IFS
    data = 1 + 4 + 8 * n                  # ESI, DLC, payload
    crc = 17 if n <= 16 else 21
    crc_field = 4 + crc + math.ceil((4 + crc) / 4) + 1  # stuff count, CRC, fixed stuff, delimiter
    nominal_bits = arb + (arb - 1) / k + tail
    data_bits = data + (data - 1) / k + crc_field
    return nominal_bits / nominal_rate * 1e6 + data_bits / data_rate * 1e6


def classic_frame_us(nbytes, rate=1e6):
    """Classic CAN 2.0A frame, worst-case stuffing, in µs."""
    return (47 + 8 * nbytes + (34 + 8 * nbytes - 1) // 4) / rate * 1e6


def schemes(drives, data_rate, worst):
    f = lambda b: fd_frame_us(b, data_rate, worst=worst)
    return {
        "ODrive CANSimple, classic CAN 1 Mbit/s":
            drives * (3 * 1000 + 100) * classic_frame_us(8),
        "ODrive messages as CAN-FD frames":
            drives * (3 * 1000 * f(8) + 100 * f(8)),
        "Nexus: SETPOINT (2 + 6N B) + STATUS 8 B":
            1000 * f(2 + 6 * drives) + drives * 1000 * f(8),
    }


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--drives", type=int, nargs="*", default=[3, 5, 10])
    p.add_argument("--data-rate", type=float, default=2.5e6)
    p.add_argument("--typical", action="store_true", help="typical, not worst-case, stuffing")
    a = p.parse_args()
    worst = not a.typical
    print(f"Load at 1 kHz, 1 Mbit/s nominal / {a.data_rate / 1e6:g} Mbit/s data, "
          f"{'worst-case' if worst else 'typical'} stuffing\n")
    print(f"{'scheme':44s}" + "".join(f"{n:>4d} drv" for n in a.drives))
    names = schemes(1, a.data_rate, worst).keys()
    for name in names:
        row = [schemes(n, a.data_rate, worst)[name] / 1e4 for n in a.drives]
        print(f"{name:44s}" + "".join(f"{x:7.0f}%" for x in row))
    print()
    for n in a.drives:
        cycle = fd_frame_us(2 + 6 * n, a.data_rate, worst=worst) + n * fd_frame_us(8, a.data_rate, worst=worst)
        print(f"{n} drives: SETPOINT + all STATUS frames take {cycle:.0f} us of each 1000 us cycle")


if __name__ == "__main__":
    main()
