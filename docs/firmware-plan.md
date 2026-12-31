# Nexus Drive firmware plan

Written 23 Dec 2026, after the PCB routing was handed to the power owner (README, 20 Dec). Step 1 (project base) is done; this file plans steps 2 onwards.

The firmware owner is the comms/MCU owner. Everything here is for `firmware/`, built from `firmware/nexus_drive.ioc`.

## Ground rules

1. **CubeMX files stay generated.** Own code goes in `firmware/Core/Src/nexus_*.c` (with its header in `Core/Inc/`, listed in `CMakeLists.txt`) or inside `USER CODE` blocks only, so the `.ioc` can be regenerated at any time (RT4 in the README expects that to happen if pins move).
2. **One module per peripheral**, each with an init, an update/service call and a status. The main loop stays a list of calls; interrupts only hand data over.
3. **NUCLEO first, drive board later.** Every step below says what can be proved on a NUCLEO-G474RE and what has to wait for a board. NUCLEO-only pin changes go in `nexus_board_nucleo.c` behind `NEXUS_BOARD_NUCLEO` (FW1).
4. **Nothing drives the gates until the fault path is proven.** GATE_EN stays low until step 8 is tested.

## Step order and why

Steps 2–5 are the bring-up order from 20 Dec. Steps 6–9 are the motor control that follows. The order is chosen so that each step can be *seen* with the equipment at hand, and so the two external dependencies (the lead's U8 decision, a drive board) block as little as possible.

| # | Step | Needs | Can be tested on a NUCLEO? |
| --- | --- | --- | --- |
| 2 | CAN-FD transport **(code done 23 Dec)** | U4 (TDC values, known) | Yes, loopback mode |
| 3 | Protocol layer + host tool | **U8 decision (lead)** | Yes |
| 4 | BM78 Bluetooth on USART3 | BM78 module in hand | Partly (remap, see below) |
| 5 | Encoders (MA702 + 2 ports) | an encoder board | Partly (SPI loopback) |
| 6 | Sensing: ADC, VBUS, currents, temps | a drive board | No (no port E ADCs) |
| 7 | TIM1 PWM + dead time + break **(code done 25 Dec)** | — | Yes, with a scope |
| 8 | Fault and state machine **(code done 25 Dec)** | DRV8353 (step 4b) | Partly |
| 9 | FOC current loop, then velocity/position | motor + drive board | No |

### Step 2: CAN-FD transport (`firmware/Core/Src/nexus_can.c`) - written 23 Dec

What went in:

- **`CAN_STB` (PC9)** is owned by this module: low wakes the TCAN1042GV, high is standby. `MX_GPIO_Init()` leaves it high, so nothing can reach the bus before the firmware decides it may, and an internal-loopback build leaves it high for good.
- **TDC (item U4):** `HAL_FDCAN_ConfigTxDelayCompensation(&hfdcan1, offset, 0)` then `HAL_FDCAN_EnableTxDelayCompensation()`, before `HAL_FDCAN_Start()`. Offset = the data sample point: **28 tq at 2.5 Mbit/s**, 14 tq at 5 Mbit/s.
- **One timing table** (item U5): one row per data rate holding seg1, seg2, SJW, the TDC offset and the rate itself; the nominal phase is fixed at 1 Mbit/s. Adding a rate is one row. `NexusCan_SetDataRate()` switches at runtime (U7), restarting the node but keeping the statistics.
- **One hardware range filter into RX FIFO 0.** Everything outside the range, and every remote frame, is dropped by the hardware and costs the MCU nothing. The range is 0x000-0x7FF (accept all) until step 3 narrows it to this node's IDs.
- **Queues:** a receive interrupt fills a 16-frame queue (the hardware FIFO is only 3 deep on this chip), and sends go through an 8-frame transmit queue that drains into the hardware FIFO. Neither ever blocks; a full queue drops a frame and counts it.
- **Error handling:** `HAL_FDCAN_GetProtocolStatus()` and `HAL_FDCAN_GetErrorCounters()` are read every service call, and a node in bus-off restarts itself after 200 ms.
- **Counters** for frames in and out, software and hardware drops, bus-off and error-passive events, restarts, TEC/REC and the last error code in each phase. Step 3 puts these in a status frame, step 4a on the Bluetooth console.

Test on a NUCLEO with **no transceiver at all**: internal loopback sends a frame to itself, which proves the clock, the filters, the FIFO and the FD/BRS flags. External loopback plus a transceiver puts real bits on the wire for a scope check of the bit time (1 µs nominal, 400 ns data) and the sample point. Only a second real node proves the timing against the robot.

**How it is built and tested.** The mode is a CMake option, so no code changes to switch:

```
cmake --preset Nucleo                                   # internal loopback (the default there)
cmake --preset Debug                                    # the drive: normal mode
cmake --preset Debug -DNEXUS_CAN_MODE=LOOPBACK_EXT      # real bits on the wire, own frames back
cmake --build --preset Debug
```

In a loopback build two things run:

1. **A self-test before the main loop** (`NexusCan_LoopbackSelfTest`): a classic 8-byte frame and a 64-byte FD frame with BRS have to come back unchanged. If either fails, the drive goes straight to the fault state and never leaves it.
2. **A probe** (`nexus_can_probe.c`, built only in a loopback build): a 24-byte FD/BRS frame every 200 ms, checked byte for byte against what was sent, plus a watch on the dropped-frame counters. Any failure latches the fault state.

So the result is visible with nothing attached but power: on a drive board the RGB LED blinks green for pass and goes solid red for fail; on a NUCLEO, LD2 blinks at 1 Hz before the test, flashes briefly each second on pass, and blinks at 5 Hz on fail.

**Still to do for step 2, on hardware:**

- Run the loopback build on a NUCLEO and confirm the self-test passes and the probe keeps running (nothing here has been on a chip yet).
- With a transceiver, check on a scope in external loopback that a bit is 1000 ns in the arbitration phase and 400 ns in the data phase, and that the sample point sits at 87.5 %.
- Against a second node (the robot's bus or our adapter once it exists), confirm the node is accepted without error frames, and force a bus-off (short CANH to CANL) to watch the recovery and the counters.

### Step 3: Protocol layer + host tool (`Core/Src/nexus_proto_*.c`)

This is **blocked on U8** (which CAN protocol the drive speaks). Recommendation, for the lead to confirm:

> Start with **ODrive CANSimple** (`node_id << 5 | cmd_id`), because the robot's STM32 already drives S1s with it, so a Nexus Drive can replace an S1 one at a time with almost no robot-side work. Keep it behind a thin protocol interface (encode/decode functions and a command table), so that a packed 64-byte FD protocol can be added later for U7 without touching the transport in step 2.

Whatever is chosen, this step also needs:

- **Node ID storage.** There are no address switches on the board, so the ID has to live in flash (one page used as a tiny settings area) and be settable over CAN and Bluetooth. Decide the flash layout here, because step 4 and step 9 both want stored settings (CAN rate, current limits, encoder offsets).
- **Missed-command behaviour.** If no `set_input_pos` arrives for N ms (start with 50 ms at a 1 kHz command rate), the drive ramps current to zero and goes to idle. The robot's 1 kHz/100 Hz rates are in the CAN bus-load note.
- A **host-side Python tool** to send and log frames. It talks to our USB-CAN adapter, which is not built yet, so until then use the robot's own bus or a loopback build.

### Step 4: BM78 on USART3, and the DRV8353 on SPI4

Both are "talk to a chip" steps and are written the same way: a small driver with a register map, a self-test at boot, and a status word.

- **4a BM78** (`Core/Src/nexus_bm78.c`): UART at 115200, the pin sequence from the BM78 notes (BT_RST_N, BT_MODE, BT_RX_IND, BT_STATUS1/2), then a text console: print status, read/write a setting, dump the CAN counters. On the NUCLEO, **USART3_RX moves to PB11** (PE15 does not exist on the 64-pin part); PB11 is BT_STATUS1 on the drive, which is unused on the NUCLEO. BT_STATUS2 (PD9) is missing there too, so the driver must work with only STATUS1.
- **4b DRV8353** (`Core/Src/nexus_drv8353.c`): SPI4, nCS on PD10, read all registers, check the ID/fault registers read sanely, then write the configuration: gate-drive current, dead time, VDS and overcurrent protection, amplifier gain, 3× or 6× PWM mode. `DRV_nFAULT` is on **PB12 = TIM1_BKIN**, so a DRV fault stops the PWM in hardware (see step 8). On the NUCLEO there is no SPI4: remap to **SPI3 (PC10–PC12) with nCS on PC5**, and read back the registers with the DRV8353 on a breakout, or wire MOSI to MISO to prove the framing alone.

### Step 5: Encoders

Three SPI buses, confirmed from the schematic: **SPI1 = rotor MA702** on the stacked encoder board (CS PC6), **SPI2 = external port 1** (CS PC7), **SPI3 = external port 2** (CS PC8).

- MA702: 16-bit transfer, 12-bit angle, SPI mode 0, up to 25 MHz. Read it from the control loop by DMA so the loop does not wait on it.
- The two external ports need to know **what encoder goes on them** — still a team question. The driver stays generic (a function pointer per port) until that is answered.
- Also here: zero offset, direction, and a plausibility check (angle jumping more than X per loop = fault).

### Step 6: Sensing

TIM1-triggered injected ADC conversions for the three phase currents (CURR_A PA0, CURR_B PC3, CURR_C PE9), plus VBUS (PA2), the three phase voltages and the three temperatures. Needs scaling constants from the schematic, a current-offset calibration at boot with the gates off, and NTC lookup tables. Mostly a drive-board step: four of these inputs are on port E/D and do not exist on the NUCLEO. (On the NUCLEO, PA2 is also the ST-LINK virtual COM port, so VBUS cannot be read there either.)

### Step 7: TIM1 PWM (`firmware/Core/Src/nexus_pwm.c`) - written 25 Dec

Centre-aligned complementary PWM at **20 kHz** (README N10, from sims C2/D2), and the break input configured as N43 requires, so a break turns all three low sides on.

What went in:

- **20 kHz, centre-aligned.** The timer counts up and down from a reload of 4000 at 160 MHz. Counting both ways puts each phase's pulse in the middle of the period, which spreads the three legs' switching instead of lining it up on one edge, and puts the middle of the period - where the phase current equals its average - where step 6 will sample it. One count is 6.25 ns, so duty resolves to about 0.025 %.
- **500 ns dead time**, a deliberately safe starting value: 1 % of the period. It is written in nanoseconds and converted to the timer's odd DTG encoding in code. The DRV8353 inserts dead time of its own (set over SPI in step 4b) and the two **add up**, so both have to be measured on a scope before either number is trusted.
- **The break (N43).** `DRV_nFAULT` low clears the master output enable in hardware, with no software in the path. The idle levels are set so the high sides go off and the low sides go on (OISx = 0, OISxN = 1, OSSI set), so the motor is shorted through the low-side FETs and brakes. Automatic output enable is off, so the fault **latches**: only the firmware can restart the bridge, and only once the fault line is high again. About 50 ns of filtering keeps switching noise on the 2 kΩ pull-up from tripping it.
- **`GATE_EN` belongs to this module too**, because braking and coasting differ only in that pin: a break leaves the gate driver on (brake), while `NexusPwm_Disable()` turns it off first (coast). Nothing reaches the motor until `NexusPwm_Enable()` is called.
- **A backstop:** the fault pin is also read in software each pass. The BKIN polarity is set by two bits in two registers (BKINP in TIM1_AF1 and BKP in BDTR) and getting the pair backwards would be silent until the first real fault, so if the line is low and the hardware has not reacted, the firmware shuts the bridge down itself.
- **A software break** (`NexusPwm_TriggerBreak`, the BG bit) fires exactly the event the pin would, so the latch and the idle levels can be tested with no gate driver and no motor.

**How it is built and tested.**

```
cmake --preset Nucleo                               # demo on by default here
cmake --preset Debug                                # the drive: demo off
cmake --preset Debug -DNEXUS_PWM_DEMO=ON            # demo on a drive board - MOTOR DISCONNECTED
```

The demo repeats a 13 s cycle: 2 s with the bridge off, 5 s at a fixed 25 / 50 / 75 % duty (the window for measuring period, centring and dead time), 5 s of a 2 Hz three-phase sine between 10 % and 90 %, then a software break which it checks (the master output enable must have cleared itself and the fault must have latched) and clears. A failed break check latches the fault state on the LED, so the N43 behaviour is verified without a debugger. On a drive board the build prints a compiler warning, because the demo enables the gate driver.

On a NUCLEO, phase B's low side moves from PE10 (absent on the 64-pin part) to **PB0**, and PB12 gets the internal pull-up that the drive's 2 kΩ resistor provides.

**Still to do for step 7, on hardware:**

- Scope the six outputs in the fixed-duty window: 50 µs period, pulses centred, and about 500 ns where both FETs of a leg are off at each edge. Then trim the dead time with the real gate drive.
- Pull PB12 low with a jumper and confirm the break trips - this is the check the backstop exists for.
- The N43 bench test: motor shorted, low bus voltage, and confirm a break really does brake. Note that if the break came from a DRV8353 fault, the driver may already have turned its own outputs off, in which case the low sides do not come on; a break from the overvoltage comparator or from software is the case where braking happens.
- Set TIM1 lock level 1 once the dead time is final, so nothing can undo the break settings before the next reset.

### Step 8: Fault handling and the state machine (`firmware/Core/Src/nexus_fault.c`) - written 25 Dec

One supervisor owns three things that are really one decision - may the bridge run, and if not, why not:

- **The state machine:** idle → calibrating → ready → running, and fault from anywhere. Nothing else is allowed to put the bridge live; even the step-7 demo asks the supervisor rather than the timer.
- **The fault registry:** ten numbered faults, each latching, with the first one remembered. 1 gate driver, 2 overvoltage, 3 undervoltage, 4 overcurrent, 5 FET over-temperature, 6 motor over-temperature, 7 encoder, 8 CAN timeout, 9 self-test, 10 internal. The numbers are stable because they end up in the status frame, in bench notes, and in the LED.
- **The limits from the December sims**, in one place with the reasoning next to each: overvoltage 54 V, undervoltage 30 V, 62 A current limit derated linearly to 50 % between 40 V and 36 V, the ≈100 µs current ramp, 110 °C FET and 100 °C motor (starting values), and a 50 ms command timeout.

Two further points:

- **Each fault brakes or coasts, and that is written down per fault.** Braking means the low sides stay on and the motor is shorted, so the joint is stiff; coasting opens the bridge and the joint gives way. Overvoltage, encoder loss and a CAN timeout brake; undervoltage, overcurrent and over-temperature coast; a gate-driver fault is left exactly as the hardware left it, because touching `GATE_EN` then would release the brake the timer just applied. **These need the lead's agreement before the drive carries weight.**
- **The status LED blinks the fault number** - count the red flashes, then a pause - so a bench test needs no debugger. `Error_Handler()` now makes the power stage safe and blinks 10 rather than stopping dark.

Measurements arrive through `NexusFault_UpdateBus()`, `UpdateCurrents()`, `UpdateTemperatures()`, `NoteEncoder()` and `NoteCommand()`. Steps 5, 6 and 3 fill those in; until then the matching faults simply never fire, which is deliberate - the supervisor is written to be fed, not to guess.

**Still to do for step 8:**

- Put the brake-or-coast table and the temperature limits to the lead.
- Refuse `running` straight from `idle` once step 6 has something to calibrate.
- **FW2: configure the VBUS_FAST comparator** (README). The ~53 V hardware trip is mandatory before the first motor spin, but `VBUS_FAST` (PA1) is only an analog GPIO in the `.ioc` today - no comparator, no reference, no route to TIM1's break. That needs an `.ioc` change and a CubeMX regeneration, so it is a step of its own. The firmware overvoltage check is the slow backstop, not a replacement.

### Step 9: Control

FOC current loop first (Clarke/Park, two PI loops, SVM), on the bench with a current probe before a motor. Then velocity and position loops to match the ODrive commands the robot sends. This is the largest step and does not start before steps 5–8 work on real hardware.

## What is blocking what

- **U8 (lead):** blocks step 3 and everything above it that uses commands. Step 2 does not care.
- **A drive board:** blocks steps 6 and 9, and the real test of 4b, 5 and 7.
- **Encoder choice for the two external ports (team):** blocks half of step 5.
- **U7 (5 Mbit/s or not):** does not block anything if the timing table of step 2 is built as described.

## What to do next, in order

1. ~~Step 2 code~~ - done 23 Dec, builds clean, **not yet run on a chip**.
2. Flash the `Nucleo` preset and watch LD2: that closes step 2 for the loopback case.
3. Ask the lead for U8, and the team for the external encoder type.
4. ~~Step 7 (PWM and break)~~ - done 25 Dec, builds clean, **not yet run on a chip**. Flash the `Nucleo` preset and scope PA8/PA7 (phase A) and PB0 (phase B low): that closes it.
5. ~~Step 8 (faults and the state machine)~~ - done 25 Dec, builds clean, **not yet run on a chip**.
6. Then 3 once U8 is answered, 4a/4b and 5 as parts arrive, FW2 (the comparator) with the next CubeMX regeneration, and 6 and 9 when a board exists.
