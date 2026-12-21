# Nexus Drive CAN-FD protocol (v1, draft 22 Dec 2026)

Replaces ODrive CANSimple for the 10-DOF legs, with room left for a torso bus later.

**Status:** draft. Agree it with the main-controller owner before firmware depends on it.
Code: [`nexus_can_protocol.h`](../firmware/Core/Inc/nexus_can_protocol.h) / [`.c`](../firmware/Core/Src/nexus_can_protocol.c) (drive), [`nexus_can.py`](../firmware/tools/nexus_can.py) (Python codec, same bytes), [`can_busload.py`](../firmware/tools/can_busload.py) (load model).

## Why not ODrive CANSimple

The robot runs 1 kHz position control with ODrive's set: `Set_Input_Pos`, `Get_Encoder_Estimates` and `Get_Torques` at 1 kHz, plus `Heartbeat` at 100 Hz. That is 3.1 frames per drive per millisecond.

At 1 Mbit/s nominal / 2.5 Mbit/s data, every CAN-FD frame costs about **50 µs whatever its payload**. Arbitration, ACK, end of frame and the gap between frames always run at the 1 Mbit/s nominal rate, and the CRC adds more. A 4-byte frame takes 63 µs and an 8-byte frame 79 µs. So the load comes from the number of frames, not their size, and the protocol is built to send fewer frames:

| Bus, 1 kHz, worst-case stuff bits | 3 drives | **5 drives (one leg)** | 10 drives |
| --- | --- | --- | --- |
| ODrive CANSimple, classic CAN 1 Mbit/s | 126 % | 209 % | 418 % |
| ODrive messages as CAN-FD frames, 2.5 Mbit/s | 73 % | 122 % | 244 % |
| **This protocol, 2.5 Mbit/s** | 36 % | **57 %** (52 % typical stuffing) | 109 % |
| This protocol, 5 Mbit/s | — | 38 % | 71 % |

Regenerate with `python firmware/tools/can_busload.py [--typical] [--drives 5] [--data-rate 5e6]`.

## Bus

- **One bus per leg, up to 5 drives** (the robot's current wiring). Each drive has a **slot** (0–4) on its bus, stored in flash.
- 1 Mbit/s nominal, 2.5 Mbit/s data, 87.5 % sample point in both phases, BRS on, transmitter delay compensation 28 tq. See the lead review in the README. The data rate is a stored setting so a bus can move to 5 Mbit/s later.
- 11-bit IDs only. All multi-byte fields are **little-endian**, as in ODrive.

## Messages

| ID | Name | Direction | Length | Rate |
| --- | --- | --- | --- | --- |
| `0x010` | ESTOP | controller → all | 0 | on demand |
| `0x020` | SETPOINT | controller → all | 32 | 1 kHz |
| `0x100 + slot` | STATUS | drive → controller | 8 | 1 kHz, in reply to SETPOINT |
| `0x140 + slot` | FAULT | drive → controller | 8 | on change; 10 Hz while a fault is active |
| `0x600 + slot` / `0x680 + slot` | CONFIG req / rsp | both | — | reserved, defined later |

Lower IDs win arbitration, so ESTOP beats everything, and SETPOINT beats the replies to the previous cycle.

### SETPOINT (`0x020`, 32 bytes)

One frame carries the commands for every drive on the bus.

| Byte | Field | Type |
| --- | --- | --- |
| 0 | `seq`, increments every cycle | u8 |
| 1 | `enable_mask`: bit *n* = slot *n* closed loop; 0 = idle (PWM off) | u8, bits 5–7 zero |
| 2 + 6·*n* | slot *n* `pos` | i16, × pos_fs / 32767 rad |
| 4 + 6·*n* | slot *n* `vel_ff` | i16, × vel_fs / 32767 rad/s |
| 6 + 6·*n* | slot *n* `torque_ff` | i16, × torque_fs / 32767 N·m |

2 + 5 × 6 = 32 bytes, an exact CAN-FD length, so no padding. A leg with fewer drives still sends 32 bytes; unused slots are ignored.

### STATUS (`0x100 + slot`, 8 bytes)

Replaces encoder estimates, get torques and the heartbeat.

| Byte | Field | Type |
| --- | --- | --- |
| 0 | `pos` estimate | i16, pos scale |
| 2 | `vel` estimate | i16, vel scale |
| 4 | `torque` estimate (Iq × Kt) | i16, torque scale |
| 6 | bits 0–1 state (0 idle, 1 calibrating, 2 closed loop, 3 fault); bit 2 saturated; bit 3 watchdog; bit 4 E-stop latched; bit 5 derated; bits 6–7 reserved | u8 |
| 7 | `seq_echo`: `seq` of the SETPOINT this answers | u8 |

The torque *target* from `Get_Torques` is dropped: the controller already knows what it commanded.

### FAULT (`0x140 + slot`, 8 bytes)

| Byte | Field | Type |
| --- | --- | --- |
| 0 | fault bits (list to be defined with the fault handling code) | u32 |
| 4 | VBUS | u16, 10 mV |
| 6 | FET temperature | i8, °C |
| 7 | motor temperature | i8, °C |

### ESTOP (`0x010`, 0 bytes)

Every drive on the bus disarms at once and sets the E-stop flag. The latch clears only when the drive's enable bit has been seen at 0, so a drive never re-arms from a stale mask.

## Scaling

Values are **joint (output) side**, after the gear ratio. Raw ±32767 maps to ± full scale. Values beyond full scale are clamped, and in STATUS the saturated flag is set. −32768 is never sent.

| Field | Default full scale | Resolution |
| --- | --- | --- |
| pos | ±π rad | 96 µrad (0.0055°) |
| vel | ±64 rad/s | 2.0 mrad/s |
| torque | ±64 N·m | 2.0 mN·m |

- The full-scale values are drive config. Both ends of a bus must use the same values; the controller reads them at start-up over CONFIG.
- Position is absolute joint angle within ±π. That covers every leg joint, and the MA702 behind the gearbox is coarser than 96 µrad. A joint that needs more range gets a larger pos_fs.
- **Torque full scale is a placeholder** until the gear ratio is fixed. Peak joint torque is 12 N·m × the ratio; choose torque_fs just above that.

## Timing

1. The controller sends SETPOINT at a fixed 1 kHz.
2. Each drive answers within 50 µs with STATUS, built from its latest estimate. Every drive samples in the same cycle, and the replies queue up by slot.
3. With 5 drives the whole exchange takes about 0.57 ms of each 1 ms cycle (worst-case stuffing).

**Watchdog:** a drive that gets no valid SETPOINT for 20 ms (configurable) disarms, sets the watchdog flag and reports idle. Gaps in `seq` are counted for diagnostics but don't disarm the drive.

## Open points

- Confirm with the main-controller owner: the broadcast SETPOINT, the default scales, and whether `vel_ff` is needed. Dropping it gives 4-byte slots: 22 bytes, sent as a 24-byte frame, for about −3 % load.
- Gear ratio → torque_fs.
- CONFIG messages (parameter get/set, saving to flash, slot assignment) and the fault bit list.
- The C test (`firmware/test/test_can_protocol.c`) has only been compile-checked so far; run it on a PC with gcc. The Python codec passes the same golden bytes.
