# Nexus Drive

**Nexus Drive** is an open-hardware motor driver we are designing for a humanoid robot's joints.

The goal is a compact board that can sit near each joint actuator and drive its motor accurately and efficiently. It should also report back to the robot's main controller.

> **Status:** 🚧 Early development. The schematic is complete (power stage, DC-link bank, power input + TVS + logic supplies, gate driver, MCU, CAN-FD, Bluetooth, encoders, sensing; ERC has 0 errors). Open items are listed in the reviews below. The PCB is being redesigned for the actuator: see [PCB plan](#pcb-plan-new-board).

---

## Repository layout

```
Nexus_drive/
├── hardware/                     KiCad 10 project (open nexus_drive.kicad_pro)
│   ├── nexus_drive.kicad_pro     Project file
│   ├── nexus_drive.kicad_sch     Root schematic sheet
│   ├── power_input.kicad_sch     XT60 input, TVS, LM5069 hot-swap, bus damper, +12 V / +5 V / +3.3 V supplies
│   ├── bulk_capacitance.kicad_sch  DC-link ceramic bank (36 × 4.7 µF 100 V)
│   ├── gate_driver.kicad_sch     DRV8353S gate driver and support parts
│   ├── h_bridge.kicad_sch        One half-bridge (MOSFETs, shunt, phase output), used 3× for phases A/B/C
│   ├── current_sense.kicad_sch   RC filters on the current-sense amplifier outputs
│   ├── stm32g474.kicad_sch       STM32G474METx MCU, SWD, status LEDs, BM78 Bluetooth
│   ├── can_fd.kicad_sch          TCAN1042GV CAN-FD transceiver and pass-through connector J3
│   ├── encoders.kicad_sch        On-board MA702GQ encoder and the external sensor connector J5
│   ├── sensing.kicad_sch         Bus and phase voltage dividers, FET and motor temperature inputs
│   ├── comms-mcu-review.md       Comms/MCU reference: pinouts, part choices, CAN bus load, firmware notes
│   ├── nexus_drive.kicad_sym     Project symbols (TCAN1042GV, MA702GQ, EMI filter)
│   ├── nexus_drive.kicad_pcb     PCB layout (being redesigned, see PCB plan)
│   ├── fp-lib-table, sym-lib-table   Project library tables
│   └── lib/                      Project-local symbol and footprint libraries (moteus)
├── firmware/
│   ├── STM32G474 Pinout.ioc      STM32CubeMX pin and clock configuration for the MCU
│   └── Core/                     Status LED driver (nexus_status_led.c/.h)
├── sim/                          ngspice hot-plug simulations and results
├── docs/
│   └── power-stage.md            Power stage design notes
├── LICENSES/, NOTICE.md          Attribution for files derived from mjbots moteus (Apache-2.0)
└── README.md
```

Folders for fabrication outputs (Gerbers, BOM, pick-and-place) and datasheets will be added as the design matures.

## Design goals

These are the intended targets. Values still marked **TBD** will be filled in as we choose parts. The power stage is described in detail in [docs/power-stage.md](docs/power-stage.md).

- **Motor type:** Brushless DC / PMSM motors used in humanoid joint actuators
- **Control:** Field-oriented control (FOC) for smooth, quiet torque control
- **Feedback:** Rotor position sensing (e.g. a magnetic encoder) and phase current sensing
- **Communication:** A bus to the robot's main controller, such as CAN / CAN-FD
- **Protection:** Over-current, over-voltage, under-voltage and over-temperature protection
- **Form factor:** Small enough to mount on or inside the joint actuator

### Planned specifications

| Parameter | Target |
| --- | --- |
| Battery | 12S3P Li-ion / LiPo: 36–50.4 V (44–48 V nominal) |
| Continuous / peak phase current | TBD (depends on the motor) |
| Microcontroller | STM32G474METx (LQFP-80, 170 MHz Cortex-M4) |
| Gate driver | TI DRV8353S (SPI-configured, integrated current-sense amplifiers) |
| MOSFETs | 6 × onsemi FDMT80080DC (80 V, 1.35 mΩ) |
| Current sensing | 3 low-side shunts (value TBD) |
| Overvoltage protection | Input TVS, on-board hot-swap inrush limiter (LM5069 + 100 V FET), 100 V ceramic DC-link bank with RC damper, hardware OV comparator trip. No tall capacitors (N46). |
| Encoder interface | 3 × SPI: on-board MA702GQ magnetic encoder, 2 external connectors |
| Communication | CAN-FD (TCAN1042GV), daisy chain through J3 (6-pin JST-PH: bus in + bus out), Bluetooth (BM78) |
| Board dimensions | Ø90 mm round with a flat edge on the gearbox side, 4 × M3 mounting holes (see [PCB plan](#pcb-plan-new-board)) |

### Note: bulk capacitance on the battery bus

*Updated 10 Dec 2026 (N46).* The board has **no tall bulk capacitors**; the lead ruled them out for the housing. The bus is the 36 × 4.7 µF 100 V ceramic bank (as on moteus x1) plus an RC damper (R67 + 8 × 10 µF). The hot-plug ringing that bulk electrolytics used to damp is now prevented by an on-board **hot-swap inrush limiter** (U13 LM5069 + Q8), which charges the bus slowly. See N46 in the 9 Dec review for the design and the remaining steps. Ceramics lose 50–70 % of their capacitance at 50 V, so the real bus capacitance is only about 100 µF.

## Schematic review (23 Nov 2026)

This review covers the schematic at commit `200ccbd`. It was checked against the KiCad netlist, ERC, DRC (schematic parity) and the pin plan in `firmware/STM32G474 Pinout.ioc`. Item numbers continue from the 3 Nov review, so they can be tracked.

**Design intent: the board is deliberately over-specified.** The first target motors are the CubeMars **RO80 KV105** (≈15 A rated, ~50 A peak) and **RO100 KV55 Standard** (with Hall and temperature sensors; ≈20 A rated, ~62 A peak) at 48 V. The power stage keeps moteus x1's 120 A-class parts so that larger motors can be used later.

**Checks:**
- **ERC:** 0 errors, plus 9 library-symbol warnings.
- **Schematic parity with the PCB:** 0 issues.
- **Pin plan:** all 40 pins in the `.ioc` match the schematic net for net. That covers PWM on TIM1, nFAULT on TIM1_BKIN, the three phase currents on ADC1/2/3, SPI4 for the DRV8353, FDCAN1 and USART3.

### ✅ Fixed since 3 Nov
| Item | Now |
|---|---|
| N1 | C23 (VGLS) returns to `GNDPWR`. |
| N2 | NT8 joins `GND` and `GNDPWR` once, under the driver. |
| N5 | C38 (22 µF 25 V) added on +12 V (VM). |
| N6 | The phase pads were replaced (`PhasePad_1.91mm`), and the drill errors are gone. |
| N7 | R39 (1k) and D7 (ESD) protect the motor thermistor input. Firmware must subtract 1k from the reading. |
| N11 (part) | The thermistor pull-ups moved to `+3VA`. |
| N12 | PTC fuses F1/F2 feed the external encoder power. |
| N14 | `nexus_drive` is now in `sym-lib-table`. |
| N16 | The board outline exists. |
| N17 (part) | PD10 is labelled `DRV_nCS` in the `.ioc`. |
| — | External connectors are merged as the mechanics require: J3 (CAN in/out + motor thermistor) and J5 (both encoder ports). The pinouts in `CHANGES_connectors.txt` match the netlist. |

### 🔴 Must add before the PCB can work
- [x] **N20: power input.** `Power Input` sheet: J4 XT60PW-M (matches the PDB's XT60 outputs; pad 1 = −, pad 2 = +).
- [x] **N21: logic supplies.** Copied from moteus x1: MAX17760 (U7) V+ → +12 V, TPS629203 (U8) +12 V → +5 V, TPS629203 (U9) +5 V → +3.3 V, with test points TP1–TP3 and a 5 V bench input (J6, D11).
- [x] **N22: DC-link capacitance.** `DC Link Bank` sheet: C39–C74, 36 × 4.7 µF 100 V (as moteus x1). Plus C83/C84, 2 × 100 µF 80 V bulk at the input (not on moteus). Simulation: hot-plug peak ≈ 60 V instead of 99 V (see `sim/results.md`).
- [x] **N23: input TVS.** D10 SMBJ51D from V+ to GNDPWR (as moteus x1). Regen must still be limited in firmware (see N27).
- [x] **N4: stop routing until N20–N23 are drawn.** N20–N23 are drawn. The old placement and routing were for the Ø65 outline, which does not fit the actuator, so the board is re-laid on the new outline (see [PCB plan](#pcb-plan-new-board)).
- [x] **N3: FL1 (TDK ACT1210D) pinout verified.** The TDK datasheet gives windings 1–4 and 2–3, which matches the symbol and footprint (pads 1/2 on one side, 4/3 on the other).

### 🟠 Should fix
- [x] **N24: C20 (DVDD, 1 µF) returns to `GNDPWR`.** *Closed 2 Dec: correct per TI pin table (see 30 Nov).* The DRV8353 datasheet places the DVDD capacitor to **AGND** (`GND` here). Move it to `GND` next to pin 25.
- [x] **N11 (rest):** decided 30 Nov: VREF stays on `+3V` for the prototype; firmware calibrates the current-sense offsets at startup (gates off). Moving VREF to `+3VA` remains an option for the next revision.
- [x] **N12 (rest):** accepted for the prototype (30 Nov): a hard short on an encoder cable may reset the MCU before F1/F2 trip. A separate encoder supply can be added in a later revision.
- [x] **D7:** Nexperia PESD5V0S1BA,115 (SOD-323). See `hardware/comms-mcu-review.md`.
- [x] **N9:** the DRV8353S gain is set over SPI, so it is a firmware setting: start at gain 20 (±140 A) for bring-up, gain 40 (±70 A) once the motor currents are known.
- [x] **N10 and N13 are carried over and still open:** *N10 decided 10 Dec, see below.* gate-drive budget against PWM frequency; thermal design for the over-spec rating.

### 🟡 Housekeeping
- [x] **N8:** superseded. J1 and the HC-05 are replaced by an on-board BM78 (U10).
- [x] **N15:** U6 matches the KiCad library pad-for-pad. It sits on the bottom side (facing the magnet), so the board stores it mirrored.
- [x] **N17:** J2 is now the standard ARM Cortex 10-pin SWD header (keyed, 1.27 mm). Y1 = ABM8-16.000MHZ-9-D1G-T (−40 to +85 °C) with 2 × 10 pF.
- [x] **N18:** keep the 120 Ω + JP2 for this revision; revisit split termination if the harness fails EMC testing.
- [ ] **N19:** commit the literature review (moteus, ODrive, ODESC, ODRI) to `docs/`.
- [x] The status line at the top of this README is up to date.

**Most important now:** N26–N27 below, then update the PCB from the schematic (N4).

## Power input and RO100 KV55 Standard check (25 Nov 2026)

Motor: CubeMars **RO100 KV55 Standard**, the version with Hall and temperature sensors (48 V, 4 N·m / 20 A rated, 12 N·m / 62 A peak, 143 mΩ and 137 µH phase-to-phase, 21 pole pairs, no-load ≈ 2550 rpm, rotor inertia ≈ 8700 g·cm², 710 g). This board has no Hall inputs; the MA702 encoder gives the rotor angle, so the motor's Hall wires stay unconnected.

**Works with the motor:** electrical frequency ≤ 893 Hz (34 PWM periods per cycle at 30 kHz); ripple ≈ 3.9 A p-p at 30 kHz; gain 40 gives ±70 A (40 mA/LSB) over the 62 A peak; DC input ≈ 19 A at rated and ≈ 37 A for 12 N·m at 1000 rpm, within XT60 ratings; FET conduction ≈ 2.4 W at rated current; VBUS range 73 V.

- [x] **N25: logic supplies start at very low input voltage.** Fixed: R51 (3.32 MΩ) / R52 (140 kΩ) divider on MAX17760 EN/UVLO, so the supplies turn on at ≈ 30 V (V_th 1.215 V) and stay off during PDB precharge. EN sees ≈ 3.2 V at 80 V (abs max 26 V).
- [ ] **N26: ground tie location.** moteus ties GND to GNDPWR at the power input; here NT8 sits under the DRV8353. The 12 V buck's output caps (C80, C81) return to GND, so its switching current flows through NT8. Place the power-input block right next to NT8, or move the tie.
- [x] **N27: regen.** The rotor alone stores ≈ 31 J at 2550 rpm. The bus (≈ 270 µF) can absorb only ≈ 0.14 J between 50.4 V and 60 V. If the battery or PDB disconnects while the joint is braking, the bus will pump past 80 V within milliseconds. Limit regen current in firmware using VBUS, apply the "short the motor" strategy on overvoltage, and decide on a brake chopper. **2 Dec:** decided in N40 (firmware flux braking + optional DNP chopper footprint) and N36 (hardware overvoltage trip).
- [x] **N28: pick MPNs** for C83/C84 (≥ 80 V, ESR ≈ 0.2–0.4 Ω, 10 × 10 mm). *Done 2 Dec; the schematic and README name different parts, see N41.*
- [x] **N30: motor temperature sensor.** Confirmed by the team (1 Dec): RO80 and RO100 both use a **10 kΩ NTC, B = 3950**. This matches R35 (10 kΩ), so no schematic change. Still to confirm for the harness: which two wires of the Hall/temperature lead it uses, and whether one is shared with Hall GND (they go to J5 pins 13/14).
- [ ] **N29: +3.3 V budget.** TPS629203 is a 300 mA part. The MCU, MA702 and LEDs use ≈ 100–150 mA, leaving ≈ 150 mA for both external encoders. Their PTCs hold 100 mA each, so check the real encoder current or use a higher-current buck for +3.3 V. **Update 30 Nov:** U9 runs from +5V, so U8 (+5V, also a 300 mA TPS629203) carries the whole logic load: ≈ 130–330 mA estimated with CAN TX, BM78 and D9. Proposal: TPS629206 (600 mA, same package and pinout) for U8 and probably U9; check L1/L3 current rating.


## Schematic review (30 Nov 2026)

This review covers branch `comms/bluetooth-bm78` at commit `34ca7fb`. That commit includes `schematic-power-input` (`b5c2cdf`). It was checked against the KiCad netlist, ERC, DRC, the TI and Microchip datasheets cited in the commits, and `sim/results.md`. Item numbers continue from N30 above.

**Checks:**
- **Parts:** 208.
- **ERC:** 0 errors and 12 warnings: library-symbol mismatches, plus MAX17760 pin-type warnings that are harmless.
- **PCB:** not updated yet. There are 118 schematic-parity issues until the PCB is updated from the schematic.

**Verdict:** N20–N23, the blocker in the last three reviews, is closed. The power tree, DC-link bank and input protection are drawn, and the communications changes are well sourced.

### ✅ Verified
- **U9 (+3.3 V):** FB/VSET is left open. The TPS629203 datasheet (SLVSGE2, VSET table) says "249 kΩ or larger/open → 3.3 V", so the rail is 3.3 V. R48 (52.3k) on MODE/S-CONF selects internal VSET, 2.5 MHz, forced PWM.
- **U8 (+5 V):** R46 (80.6k) on FB/VSET gives 5.0 V. R44 (42.2k) selects internal VSET and auto PFM/PWM.
- **U7 (+12 V):** R49/R50 give about 12.0 V, and R51/R52 set the start voltage at about 30 V. The drivers therefore stay unpowered through most of the PDB precharge.
- **Hot-plug** (`sim/results.md`): with the bank, bulk capacitors and TVS, the peak is about 60 V. Without them it's 99 V.
- **N24 can be closed.** TI's pin table for the 40-pin package says the DVDD capacitor goes "between the DVDD and GND pins", and pin 39 is "Device power ground". C20 is on `GNDPWR` (U5 pin 39), which is correct. The "known issue" about a `GNDPOWER` label in the `b5c2cdf` commit message doesn't match the files: C20 is connected on both branches.
- **Communications:** J3 CAN pass-through, FL1 51 µH, the −40 to +85 °C crystal with 10 pF caps, the 10-pin SWD header, and D9 on +5 V (PB6/PB7/PB9 are 5 V-tolerant, per Akash's DS12288 reference).

### 🟠 Should fix or decide
- [x] **N31: rail current (follows N29).** U9 (+3.3 V) stays TPS629203: the electrical lead confirmed on 2 Dec that 0.6 A is not needed there. Still to do: change U8 to **TPS629206** (0.6 A, same family and pinout per TI's device comparison table; TPS629203 is 0.3 A). Then recheck **U7 (MAX17760)**. It feeds the DRV8353 VM (about 35–60 mA) plus the whole +5 V rail. Confirm U7's rated output current against the new 5 V load. If the 12 V rail becomes the limit, choose a larger part. *Closed 2 Dec, see N31 (update).*
- [x] **N32: bus voltage ceiling.** *Replaced by N36 (hardware trip at 52–54 V) and N40.* The FETs are 80 V, and U7's maximum input voltage is in the same range. D10 only absorbs short spikes, so regen (N27) must be capped by a firmware overvoltage trip at about 56–58 V, with a brake resistor if the motor can pump the bus above that.
- [x] **N33: BM78 antenna and population.** Place U10 at a board edge with the antenna keep-out free of copper on every layer, as the Microchip layout guide requires. Check RF range inside the actuator housing. Also decide whether every one of the 12 drivers needs Bluetooth, or whether U10 is fitted only on debug boards. It adds cost and per-board pairing. **Decided 1 Dec: U10 is fitted on every board.** The antenna placement remains for the PCB stage. *Placed 3 Dec at the top edge with an all-layer keep-out. Check RF range in the closed housing on the first board.*
- [ ] **N4 (rest): PCB.** About 90 new parts (36 DC-link capacitors, XT60, three regulators, BM78) need placing. Re-lay the power stage first, then route. Steps in the [PCB plan](#pcb-plan-new-board).

### 🟡 Housekeeping
- [x] **N34:** D11's value says "US1B", but its MPN is STPS1H100A. Make them match. *Done 2 Dec, see below.*
- [x] **N35: README numbering.** *Done when the branch was merged.* `main` has a 27 Nov review whose N25–N28 mean different things from this branch. When this branch is merged into `main`, keep this branch's README review sections and drop the 27 Nov section from `main`. Its open items (CAN pass-through, FL1 value, capacitor ratings, RGB headroom) are resolved or carried here. The only one left is to add voltage ratings to C23 (≥ 16 V) and C20 (≥ 6.3 V).

## Schematic review (2 Dec 2026): final check before layout

This review covers `main` at commit `8c09fce`, which includes the merged `comms/bluetooth-bm78` branch. It's the last schematic check before the board is re-laid on the Ø90 mm outline, done against the project goal: **a moteus x1-class (and Unitree-style, on-motor) FOC driver that drives the CubeMars RO100 KV55, with headroom for larger motors.**

**Checks:**
- **Parts and ERC:** 208 parts, all with footprints. ERC has 0 errors and 12 warnings (library-symbol copies, plus MAX17760 pin types).
- **Pin plan:** `firmware/STM32G474 Pinout.ioc` matches the MCU sheet.

### Against the goal
| Block | Nexus Drive | Verdict for RO100 KV55 (~20 A rated, ~62 A peak, 48 V) |
|---|---|---|
| Power stage | 6 × FDMT80080DC (80 V), DRV8353S, 3 × 0.5 mΩ low-side shunts, 36 × 4.7 µF 100 V bank. Same parts as moteus x1. | ✅ 120 A-class, about 2× the RO100's peak. |
| Current sense | Gain set over SPI: 20 → ±140 A, 40 → ±70 A. | ✅ Start at gain 20, then use 40 for the RO100 once the offsets are calibrated. |
| Input and supplies | XT60, SMBJ51D TVS, 2 × 100 µF 80 V bulk, MAX17760 → TPS629203 → TPS629203, starting at about 30 V. | ✅ Starts after most of the PDB precharge. See N31 for current headroom. |
| Position sensing | MA702 on the rotor axis, plus 2 external SPI encoder ports (J5). | ✅ Same idea as moteus and Unitree: rotor encoder for commutation, output encoder for the joint. See N38. |
| Communications | CAN-FD (TCAN1042GV) with pass-through, BM78 Bluetooth, 10-pin SWD. | ✅ Unitree uses RS-485, and CAN-FD is the moteus choice. Bus load was checked in `comms-mcu-review.md`. |
| Protection and sensing | DRV8353 VDS and gate faults → TIM1_BKIN, VBUS and phase-voltage dividers, 2 FET NTCs, motor NTC. | ✅, except the bus overvoltage response time (N36). |

**Verdict:** the schematic is complete in topology and the choices match the goal. Resolve N36 and N40 before layout, because they may add a trace, a pin or a footprint. The rest can be closed during layout or bring-up.

### ✅ Closed
- **N24:** C20 on `GNDPWR` is correct, per the TI pin table (see 30 Nov).
- **N35:** the 27 Nov section was dropped from `main` when the branch was merged.
- **N33:** BM78 is fitted on every board (team decision, 1 Dec). Antenna placement is covered in the PCB plan.
- **N30:** the motor NTC is 10k B3950 (team, 1 Dec).

### 🔴 Decide before layout
- [x] **N36: the bus overvoltage response is too slow for regen.** The VBUS divider filter (R24 + R25 = 99.8k, R26 = 4.7k, C31 = 100 nF) has τ ≈ 450 µs. With the PDB disconnected, 30 A of regen into the board's ≈ 270 µF raises the bus by about 0.11 V/µs, so it goes from 50 V to the 76 V input limit of U7 in about **0.25 ms**. That's faster than the filtered VBUS reading can react. Firmware alone (N27/N32) will be late. Two options: *Done 2 Dec (option 2):* second VBUS divider R55/R56 (49.9k each) + R57 4.7k + C89 1 nF (τ ≈ 4.5 µs) on the Sensing sheet → global label `VBUS_FAST` → **PA1 (COMP1_INP)**. Firmware: COMP1 against an internal DAC threshold (52–54 V), output to TIM1_BKIN2 internally (no pin), break = all low sides on. The slow VBUS ADC path (C31) is unchanged.
  1. **Minimum:** reduce C31 to about 10 nF (τ ≈ 45 µs, the same as the phase dividers) and run an ADC watchdog on VBUS.
  2. **Better, as on most commercial drives:** feed a VBUS divider tap to an STM32G474 **comparator** input. Use a spare pin (PA1, PA3, PA4, PA5, PB0 or PB2; check which are COMPx_INP in DS12288) and route the comparator output to **TIM1_BKIN2**, with the break outputs set to "all low sides on". That shorts the motor in hardware within microseconds, which is the safe response in `docs/power-stage.md`.

  Use the trip level from `docs/power-stage.md` (52–54 V). It replaces the 56–58 V in N32.

- [x] **N40: where regen energy goes (brake chopper: yes or no).** This closes the open question in `docs/power-stage.md`. The capacitors can't absorb regen on their own. One board's ≈ 270 µF stores only **≈ 0.06 J** between 50 V and 54 V, and all 12 boards together store ≈ 0.7 J. One joint braking at 200 W for 50 ms returns about **10 J**. That energy has to go to one of four places: *Done 2 Dec (layout provision, all DNP):* new sheet **Brake Chopper (DNP)**: Q7 FDMT80080DC low-side switch, U12 UCC27511A gate driver from +12 V (OUTH via R58 10 Ω, OUTL direct), R59 gate pull-down, R60 pull-down on `BRAKE_PWM` (= **PB0**, TIM3_CH3 capable) so the FET stays off in reset, D13 STPS3H100U clamp, J7/J8 solder-wire pads (V+ / BRK_SW) for an external resistor. Energy plan for now: firmware flux braking + regen limit (option 2) and a central clamp (option 4).
  1. **The battery (normal case, as on Unitree robots and moteus-based robots).** This works only while the PDB path conducts in reverse and the BMS accepts charge. Check both: the PDB main switch must not be an ideal diode, and a full 12S pack at 50.4 V may refuse charge.
  2. **The motor windings, in firmware ("flux braking", the moteus x1 approach).** Above a set voltage, the controller adds d-axis current so the extra energy turns into heat in the motor. moteus has no brake resistor and uses `servo.flux_brake_margin_voltage` and `servo.max_regen_power_W`. This needs no hardware, so put it in the firmware plan with a regen-current limit (as ODrive's `dc_max_negative_current` does).
  3. **A brake resistor on each driver (ODrive S1 style).** S1 has R+/R− outputs for an external resistor, not one on the board. At 54 V and 30 A, that's ≈ 1.8 Ω and ≈ 1.6 kW peak, which is too much heat inside a Ø90 mm actuator. **Recommended:** don't fit a resistor, but reserve a spare pin (see N39) and a footprint for an 80 V low-side FET and 2 pads, so a chopper can be added without a respin.
  4. **One central clamp on the robot's bus (like ODrive's Regen Clamp).** A single resistor outside the joints protects all 12 drivers when the battery can't accept charge. It's a separate small board, so the ordered PDB doesn't need to change.

  **Bench testing:** a lab power supply can't sink current, so the bus will rise when a motor brakes. Until 2 and 4 exist, test on the battery, or put a clamp or brake resistor on the supply output.

### 🟠 Should fix
- [x] **N31 (update):** Analog Devices lists the MAX17760 (U7) at **4.5–76 V, 300 mA**. The estimated load is about 60 mA of gate drive plus the +5 V rail (≈ 130–330 mA at 5 V, about 70–160 mA at 12 V), so roughly **130–220 mA of 300 mA**. That's OK. Change U8/U9 to TPS629206 (same footprint) for regulator headroom, but don't plan more than about 0.4 A on +5 V without upgrading U7. Measure the rail currents on the first board. *Done 2 Dec:* U8 (+5 V) → TPS629206DRLR. U9 (+3.3 V) stays TPS629203 (electrical lead, on a call on 2 Dec).
- [x] **N37: part numbers.** 111 parts have no MPN field, including U1, U2, U6, FL1 (the value has it), J3, J5, D1, D7, F1/F2 and C83/C84 (N28). Fill them in before the BOM is made. C20's "MF-CAP-0402-1uF" also needs a real part rated at least 6.3 V. *Done 2 Dec:* every BOM part now has an MPN (only test pads, solder jumpers and wire pads have none). C20 → GRM155R61E105KA12D (25 V). Stock-check fixes: C38 → 22 µF 25 V 1210 ceramic (GRM32ER71E226KE15L, same part as C78/C81/C82), C24–C26 → KEMET C1812C104K1RACTU, L2 → Sunlord SWPA6028S101MT, U2 → TCAN1042GVDRQ1, C83/C84 → EEE-FK1K101P. Recheck stock for C24–C26, L2 and C83/C84 at LCSC.
- [ ] **N38: rotor encoder resolution.** The MA702 is the entry-level MagAlpha part. For smooth low-speed torque on a humanoid joint, compare it with the higher-resolution MagAlpha parts in the same 3 × 3 mm QFN family (for example MA730), and check pin compatibility before changing. The decision can wait until bring-up, as long as the footprint stays the same.
- [x] **N10 and N13 (carried over):** *N10 decided 10 Dec, see below.* the gate-drive budget against PWM frequency, and the thermal path. The FDMT80080DC is a Dual Cool part: give the FETs a top-side thermal pad to the actuator housing, as moteus x1 assumes a heatsink. Plan this in the mech CAD now. *2 Dec:* thermal path planned with mech (housing presses on the FET tops through a 0.5 mm insulating gap pad); loss estimate in `docs/power-stage.md`. The gate-drive budget is still open.

### 🟡 Housekeeping
- [x] **N34:** D11's value is still "US1B", but its MPN is STPS1H100A. *Done 2 Dec:* value set to STPS1H100A (a Schottky suits the 5 V bench-input OR diode).
- [x] **N39:** bring 2–3 spare MCU pins (from PA1, PA3, PA4, PA5, PB0, PB2, PC5) to test pads for bring-up debugging, a timing probe or a later brake-chopper output. *Done 2 Dec:* PA3, PA4, PC5 → TP11–TP13; PA1 and PB0 used by N36/N40.
- [ ] **N19:** commit the literature review to `docs/`.

## Schematic review (4 Dec 2026): 2 Dec items checked

This review covers `main` at commit `12392bc`. It checks the 2 Dec fixes against the KiCad netlist, not only the README notes.

**Checks:**
- **Parts and ERC:** 224 parts. ERC has 0 errors and 12 warnings, the same as before.
- **DRC with schematic parity:** 0 errors. Only silkscreen warnings, the 4 board-only mounting holes, 5 library-copy notes and 494 unrouted connections (routing hasn't started).

**Verdict: the schematic is complete and can be frozen for routing.** Every 2 Dec item is closed in the files. Nothing found here needs a schematic change, apart from the part-number mismatch in N41.

### ✅ Verified in the netlist
- **N36, fast overvoltage trip:** R55 + R56 (2 × 49.9k, 0805) / R57 4.7k / C89 1 nF to `GNDA` → `VBUS_FAST` → U1 PA1 (COMP1_INP). τ ≈ 4.5 µs. Scale: 53 V → 2.38 V, and 3.3 V ≈ 73 V, so the 52–54 V trip sits mid-range for the DAC threshold.
- **N40, brake chopper (all DNP):** U12 UCC27511A IN+ = `BRAKE_PWM` (PB0), IN− = GNDPWR (non-inverting), VDD = +12 V with C90. OUTH → R58 10 Ω → gate and OUTL direct, so turn-off is fast. R59 holds the gate low, and R60 holds the input low during MCU reset. Q7 FDMT80080DC source on GNDPWR, drain on `BRK_SW`. D13 STPS3H100U (K → V+, A → BRK_SW) clamps the resistor's inductance. J7/J8 take the external resistor across V+ and BRK_SW.
- **N31:** U8 is TPS629206DRLR. L1 (DFE252012PD-2R2M) is rated well above 0.6 A. U9 stays TPS629203 (team decision).
- **N37:** every part that goes on the BOM has an MPN. The 30 without one are test points, net ties, solder jumpers, wire pads, phase pads and J6.
- **N34 and N39:** D11 is STPS1H100A in both value and MPN. PA3, PA4 and PC5 go to TP11–TP13.
- **Heat estimate** in `docs/power-stage.md`: recalculated. Conduction 3 × 20² × 2.16 mΩ ≈ 2.6 W, and switching ≈ 4.3 W at 30 kHz, both match.

### 🟠 Fix before ordering parts
- [x] **N41: C83/C84 part numbers don't match.** *Closed 10 Dec: C83/C84 removed (N46).* The schematic MPN is KNSCHA **RVT100UF80V167RV0112**, but the 2 Dec note on N37 says Panasonic **EEE-FK1K101P**. Pick one, use it in both places, and check that its ESR is in the 0.2–0.4 Ω range from N28. That ESR is what damps hot-plug ringing.

### 🟡 During routing
- [ ] **N26 (still open):** the GND–GNDPWR tie NT8 is still under U5, away from the power input. Decide it now that placement is fixed: move the tie, or route the U7 output-capacitor return so it doesn't pass through NT8.
- [ ] **N42: brake-chopper ground.** U12's input comes from the MCU (GND), but its ground is GNDPWR. *Corrected in the 4 Dec placement review:* keep U12 next to Q7, where it is now, because a short gate loop matters more. Route `BRAKE_PWM` over a solid ground plane all the way from PB0, so ground bounce stays well below the input threshold margin of about 1 V at 3.3 V logic.

### 🟡 Firmware and bring-up
- [ ] **N43: break state.** U5 is wired for 6-input PWM (INHx/INLx on separate TIM1 outputs). "All low sides on" in a TIM1 break therefore needs OISxN = 1 and OISx = 0 with OSSI set. Test it on the bench with the motor shorted at low voltage.
- [ ] **N29 (still open):** U9 stays 0.3 A. Measure the +3.3 V current with both external encoders connected.
- [x] **N10:** *decided 10 Dec, see below.* The gate-drive budget at the chosen PWM frequency (Qg × 6 × f against the DRV8353 charge-pump and VGLS limits).
- [ ] **N38 and N19:** unchanged.

## Schematic review (9 Dec 2026): full pass, moteus comparison, SMD-only bulk capacitors

This review covers the schematic on `main` at `c1c93da`. The schematic has not changed since `5ddcc87` (3 Dec). It was checked against the board-file netlist (every pin of U1, U2, U5–U12 and their passives), TI's DRV8353 pin table and Table 21, the mjbots moteus documentation, and a re-run of the team's hot-plug model. Item numbers continue from N43.

**Verdict:** the schematic is correct, and it is a moteus-class design: the same core parts as the moteus x1, plus a hardware overvoltage trip, a brake-chopper option and Bluetooth. Two small fixes are needed before ordering (N44, N45). The mech team wants SMD-only bulk capacitors, and that needs a decision first (N46). Removing C83/C84 is possible, but only with the system rules in N46.

### ✅ Verified
- **U5 pin mapping matches TI's 40-pin table:** 1 CPL, 2 CPH, 3 VM (+12 V), 4 VDRAIN (V+), 5 VCP, 21/22/23 SOC/SOB/SOA, 24 VREF, 25 AGND, 38 DVDD, 39 GND (power), 40 VGLS. `CUR1`/`CUR3` = SOC/SOA, so `CURR_C`/`CURR_A` are named correctly.
- **U5 support parts:**
  - C21 (VCP) goes from VCP to VDRAIN, as the pin description says. Its 25 V rating covers the ~11 V across it.
  - C22 is 47 nF 100 V, rated for VDRAIN.
  - C20 (DVDD) and C23 (VGLS) go to pin 39.
  - C18 (VREF) goes to AGND.
  - nFAULT and SDO have 2k pull-ups.
- **Gate drive:**
  - IDRIVE sets the edges, so there are no series gate resistors. P4's "gate resistors at the FETs" does not apply.
  - D4–D6 clamp negative low-side gate undershoot.
  - C24–C26 (0.1 µF 100 V) span each half-bridge.
- **Current-sense range:** 0.5 mΩ shunts with gain 40 give ±70 A, which covers the RO100's 62 A peak.
- **Supplies:**
  - U7: 12.0 V output, ~30 V start.
  - U8: 5.0 V. U9: 3.3 V with VSET open.
  - The U7 load is within its 300 mA rating (N31).
- **CAN and MCU:**
  - CAN: STB is pulled low (active at reset, TXD recessive), with 120 Ω on JP2, NUP2105L and the 51 µH choke.
  - MCU: BOOT0 is pulled down, NRST has its cap, VDDA/VREF+ are filtered through FB1.
- **Sensing:** the bus and phase dividers (÷22.2, 73 V full scale), VBUS_FAST (τ 4.5 µs), the FET and motor NTCs, and the brake-chopper input pull-down are correct.

### 🔴 Decide before the next PCB step
- [x] **N46: bulk capacitors, SMD only.** *Decided 10 Dec: flat parts only, options 2 + 3 together. See "N46 decision" below.* C83/C84 are already SMD parts (CP_Elec_10x10.5), but they stand **10.5 mm tall**. No 80 V electrolytic or hybrid-polymer capacitor is much lower. So "SMD only" in practice means **ceramics only**, as on moteus. The team's hot-plug model was re-run without C83/C84. It reproduces the team's ngspice results: case B gives 81.6 V / 86.4 V.

  | Bus option (battery hot-plugged, no precharge) | Peak, 0.5 µH lead | Peak, 1 µH lead | Height |
  |---|---|---|---|
  | Now: 36 × 4.7 µF + 2 × 100 µF electrolytic + SMBJ51 | 61 V | 62 V | 10.5 mm |
  | Ceramics + SMBJ51, C83/C84 removed | **81 V** | **86 V** | 1.6 mm |
  | … with an SMCJ51 (1500 W) instead | 81 V | 85 V | 2.6 mm |
  | … + damper: 8 × 10 µF 100 V 1210 in series with 0.1 Ω | 75 V | 80 V | ≈ 2.5 mm |
  | … + damper: 12 × 10 µF 1210 + 0.1 Ω | 72 V | 77 V | ≈ 2.5 mm |
  | … + 2 × 47 µF 80 V hybrid polymer | 71 V | 77 V | ≈ 10 mm |

  The battery lead's inductance and the low-ESR ceramics form an LC circuit. No board-sized SMD part damps it well, and the TVS clamps at about 82 V, which is above the FETs' 80 V rating. **A ceramics-only board cannot survive a hot-plug.** moteus works the same way: the mjbots docs say moteus uses low-ESR bulk capacitance, relies on a precharge board (power_dist or mjpower-ss), and warns against hot-plugging. Choose one:
  1. **Keep C83/C84 (recommended if any 10.5 mm space exists).** They could go on the back, or at the board edge in a housing pocket. Fix N41 at the same time.
  2. **Ceramics only, moteus-style.** Remove C83/C84. Add 8–12 × 10 µF 100 V X7S 1210 with a 0.1 Ω 2512 resistor as a damper, about 2.5 mm tall. Then make these system rules:
     - every power-up goes through the PDB precharge;
     - an XT60 is never plugged into a live bus;
     - write this rule into the README and the robot's assembly procedure.

     Also recheck N36: with about 100 µF instead of 270 µF, 30 A of regen raises the bus about 3× faster. That's 0.3–0.4 V/µs, and the bus reaches U7's 76 V limit in about 70 µs. The VBUS_FAST comparator trip (τ 4.5 µs) still reacts in time. A firmware-only response would not.
  3. **Ceramics only, with an on-board inrush limiter.** Add a hot-swap controller and a series FET. This makes hot-plug safe, but it costs board area and adds about 1.4 mΩ in the 62 A path. Only worth it if hot-plugging can't be ruled out.

### 🟠 Fix before ordering parts
- [x] **N44: no bulk capacitor on VM.** TI asks for 0.1 µF **plus ≥ 10 µF local** between VM (pin 3) and GND (Table 21: CVM1, CVM2). U5 has only C19 (0.1 µF). The nearest bulk capacitor on +12 V is C38, next to U7, about 33 mm away. Gate-drive current (≈ 35 mA average at 30 kHz, with ampere-level edges) comes from VM. Add a second 22 µF 25 V 1210 next to pin 3, the same part as C38 (GRM32ER71E226KE15L), returned to pin 39. *Done 9 Dec (schematic):* added **C91** (22 µF 25 V 1210, GRM32ER71E226KE15L) on +12V/GNDPWR beside C19. C38 changed from the old polarised symbol to a plain ceramic one, to match its MPN. **PCB:** run *Update PCB from Schematic* and place C91 next to U5 pin 3.
- [x] **N45: U7's feedback and EXTVCC return to the wrong ground.** U7 (MAX17760) grounds to GNDPWR (pins 2, 10, 11, EP), but R50 (FB divider bottom) and C80 (EXTVCC) go to **GND**. U7 then regulates against a ground on the other side of NT8, and every GND–GNDPWR voltage difference appears at FB. Move R50 pin 2 and C80 pin 2 to GNDPWR. N26 named C80 in its original text; this closes that part. *Done 9 Dec (schematic):* R50 pin 2 and C80 pin 2 are now on GNDPWR. C81 (U7 output cap) shared the same ground symbol and moved with them. That is also correct, because a buck's output cap belongs in U7's own power-ground loop. **PCB:** update from schematic; these three pads now go to the GNDPWR side of NT8.
- [x] **N41:** moot, C83/C84 removed (N46).

### 🟡 Worth doing
- [x] **N47: VREF from the clean rail.** VREF (pin 24) is on `+3V`, but the ADC reference is `+3VA` (after FB1). The CSA zero sits at VREF/2, so +3V noise appears on all three current readings. Moving VREF and C18 to `+3VA` makes them ratiometric with the ADC. Firmware offset calibration covers the DC part either way. *Done 9 Dec (schematic):* U5 pin 24 and C18 are on +3VA. The nFAULT/SDO pull-ups stay on +3V. **PCB:** update from schematic.
- [x] **N48: optional gate footprints.** *Not needed (team, 10 Dec): IDRIVE sets the edges.* `docs/power-stage.md` lists optional 0 Ω series gate resistors and 10–100 kΩ gate pull-downs, but neither is in the schematic. With IDRIVE they aren't required. Six 0402 0 Ω footprints are cheap insurance if ringing needs slowing on the first board. Decide now, before the gates are routed.
- [x] **N10, PWM frequency: decided 10 Dec: bring-up at 15–20 kHz**, raise only if ripple or noise needs it (≈ 18–23 mA gate drive, about half the 30 kHz switching loss). the FDMT80080DC has Qg 195 nC, so 30 kHz means ≈ 35 mA of gate drive and 4.3 W of switching loss, the largest loss in the stage. mjbots' hardware table lists the moteus x1's default PWM as **15 kHz**. Plan bring-up at 15–20 kHz and raise it only if current ripple or noise needs it.
- [x] **N49: README spec table.** It lists an "anti-spark connector", but XT60PW-M is not anti-spark. Replace it with "inrush handled by PDB precharge" (and the N46 rules). *Done 9 Dec.*

### N46 decision (10 Dec 2026): flat parts only + on-board hot-swap

The lead wants no tall capacitors. C83/C84 are **removed**. Two things replace them on the `Power Input` sheet (A3 now, new block on the right half):

1. **Hot-swap inrush limiter.** U13 **LM5069MM-2** (TI, 9–80 V, 100 V abs max, auto-retry, LCSC C111822) driving Q8 **PSMN2R3-100SSE** (Nexperia, 100 V, 2.3 mΩ, LFPAK88, made for hot-swap: 33 A at 50 V for 1 ms). The XT60 (J4) and TVS D10 are now on a new net **VBAT_IN**; the board bus **V+** only connects through Q8. When the battery is plugged in, Q8 is off, so the ceramic bank never sees the step and can't ring. Q8 then charges V+ slowly.
   | Setting | Part | Value |
   |---|---|---|
   | Start-up slew (dv/dt method) | C94 3.3 nF 100 V C0G + R63 1 k | 16 µA / 3.3 nF ≈ 4.8 V/ms → 0 to 50 V in ≈ 10 ms, ≈ 1.2 A inrush, ≈ 0.3 J in Q8 |
   | Current limit | R61 1 mΩ 2512 (Kelvin) | 55 mV → 55 A (48.5–61.5 A) |
   | Circuit breaker (fast short trip) | same | 105 mV → 105 A, ≈ 1 µs |
   | Power limit (during faults) | R62 24.9 k | ≈ 250 W at Vds 50 V |
   | Fault timer | C93 22 nF | ≈ 1 ms, then retry at 0.5 % duty |
   | UVLO / OVLO | R64 191 k / R65 10.7 k / R66 8.06 k | on > 32 V, off < 28 V; off > 65 V |
   | VIN bypass | C92 0.1 µF 100 V | placed at R61's input, not at U13 (TI layout note) |

   PGD (U13 pin 8) is left unconnected. Regen still flows back to the battery: through Q8 when on, through its body diode when off. Cost: ≈ 3.3 mΩ more in the battery path (≈ 1.3 W at 20 A, ≈ 5 W at 40 A).
2. **Bus RC damper.** R67 0.1 Ω 2512 in series with C95–C102 (8 × 10 µF 100 V X7S 1210) from V+ to GNDPWR. It damps the battery-lead / ceramic-bank resonance (≈ 1 µH with ≈ 100 µF gives ≈ 15–20 kHz, right at the PWM frequency).

Everything is ≤ 2.5 mm tall. The PDB precharge is no longer required for safety, but it does no harm.

**Still to do:**
- [ ] **PCB (power owner): Update PCB from Schematic.** Removed: C83, C84. Added: U13, Q8, R61–R67, C91–C102. Net changes: J4 +, D10, C92, R61, R64 and U13 pin 2 → `VBAT_IN`; R50, C80, C81 → `GNDPWR` (N45); U5 pin 24 and C18 → `+3VA` (N47).
- [ ] **PCB placement:** J4 → D10 → R61 → Q8 → bus, in a short straight line. C92 at R61's input pad. U13 within about 10 mm of R61 and Q8. R61 sensed with **Kelvin traces** to U13 pins 2 (VIN) and 1 (SENSE). The small grounds of U13 (R62, C93, C94, R66) join at U13 pin 5, then one via to GNDPWR. C91 next to U5 pin 3 (N44). The damper next to the ceramic bank, with a short V+/GNDPWR loop.
- [ ] **PCB copper:** VBAT_IN and the R61/Q8 path need the same width as the main bus (outer layers plus inner planes, via strips). Give the Q8 drain tab at least about 1.5 cm² of copper with thermal vias. R61 dissipates about 1.6 W at 40 A.
- [ ] **Simulation (comms/MCU owner, next task):** (a) hot-plug: VBAT_IN peak with a 0.5 and a 1 µH lead, with only C92 + D10 at the input; it must stay well under 100 V. (b) Start-up: the V+ ramp, Q8 power and energy against its SOA. (c) A short on V+: breaker trip, TVS clamp when Q8 opens, Q8 SOA during retries. (d) Damper: bus impedance (AC sweep) and R67 ripple power at 15–20 kHz PWM. (e) Regen with the battery disconnected and only ≈ 100 µF on the bus: VBUS_FAST trip timing (N36). TI publishes a PSpice model of the LM5069; ngspice may need a simple behavioural version.
- [ ] **BOM:** confirm LCSC stock for PSMN2R3-100SSEJ (fallback: PSMN4R8-100BSE, D2PAK, LCSC C478006, 4.8 mΩ, ≈ 4.5 mm tall), CRF2512-FZ-R001ELF and GRM32EC72A106KE05L.
- [ ] **Firmware:** limit the battery current to about 40 A, so U13's 48.5 A minimum current limit never trips during normal driving.

### Compared with moteus x1

| | moteus x1 (mjbots docs, team notes) | Nexus Drive |
|---|---|---|
| Input | 10–54 V (≤ 12S) | 36–50.4 V (12S) |
| Peak phase current | 120 A | sensed to ±70 A (gain 40) or ±140 A (gain 20); motor needs 62 A |
| Core parts | STM32G474, DRV8353, 0.5 mΩ shunts, 36 × 4.7 µF | same |
| Bus protection | low-ESR ceramics, external precharge, firmware OV fault and flux braking | same, plus a **hardware** OV comparator trip (VBUS_FAST → TIM1 break) and a brake-chopper footprint |
| Encoders | on-board AS5047P; aux ports with SPI, I²C, UART, quadrature, Hall, sin/cos, BiSS-C, RS422 | on-board MA702, 2 × external SPI only |
| Extras | none of these | Bluetooth (BM78), FET HS/LS NTCs, phase-voltage sense |
| Default PWM | 15 kHz | 15–20 kHz (N10, decided 10 Dec) |

On paper, the electrical design matches moteus x1 and adds protection. Whether it performs at that level depends on the parts that aren't proven yet: the PCB copper (phase and source paths, see the PCB review), the thermal path through the housing, and the firmware (FOC tuning, flux braking, fault handling), which is the most mature part of moteus.

## PCB placement review (4 Dec 2026)

This review covers the placement on `main` at commit `12392bc`. It was checked against 3D renders of both sides, the part positions in `nexus_drive.kicad_pcb`, and the guide drawings on Dwgs.User. Coordinates are in mm from the motor axis (215, 100), with +X toward the flat and +Y downward as in KiCad. Item numbers P1–P8 are for the PCB.

**Verdict:** the placement is well thought out, and the power stage and heat-sink area are right. **Answer P1 with the mech team before routing.** P2–P4 are routing work.

### ✅ Good
- **Outline and holes:** Ø90 with the flat at +38.5. H1–H4 are at (±21.8, ±30), which matches the CAD.
- **U6:** on the back, exactly on the motor axis.
- **Power stage:** Q1–Q6 in 3 columns with the shunts R14–R16 below. The phase pads X1–X3 are at the bottom edge (y = +37), where the guide drawing shows the motor phase leads. C39–C74 are on the back, directly under the FETs.
- **Heat-sink contact area** (x ±17.6, y +8.4 to +27.2): only Q1–Q6 and TH1/TH2 (0603) are inside, so nothing is taller than the FETs. D5 and D6 sit just outside it.
- **MCU and ground tie:** U1 is on the back above U5, so the gate, sense and SPI paths are short. NT8 is 1.6 mm from U5.
- **BM78 (U10):** at the top edge, with an all-layer keep-out under the antenna.

### 🔴 Ask the mech team before routing
- [x] **P1: cable exit side.** *Decided 7 Dec: the connectors stay on the left edge and the mech team builds the housing's cable exit around the board. J3, J4 and J5 can be routed as placed.* The guide drawing ("Ø15 cable notch in housing", at about x = +46) and the PCB plan put the housing's cable notch on the **gearbox side (+X, the flat)**. J4 (XT60), J3 (CAN) and J5 (encoders/NTC) are all on the **left edge (x ≈ −22 to −37)**, about 80 mm away. The 3 Dec notes say "all cables on the left edge", but no mech decision moving the notch is recorded. "Lessons from the first layout" says not to place edge connectors until the cable exits are confirmed. Confirm the exit side with mech. If the notch stays at +X, the connectors have to move before routing.

### 🟠 Fix during placement and routing
- [x] **P2: U5 decoupling.** C18–C23 are 5–8 mm from U5's centre, about 4–6 mm from the pins. Move the VM, VCP, CPH/CPL, VGLS and DVDD capacitors to within about 1–2 mm of their pins. There's free space either side of U5. *Done 6 Dec* (commit a9606f5). The new C91 (N44) also goes beside pin 3.
- [ ] **P3: current-sense routing.** The Kelvin traces run about 32 mm from the shunts (y = +29.5) to U5 (y = −3). Route each SNx/SPx pair together on an inner layer next to the GND plane, away from the SHx switch nodes and the gate traces.
- [ ] **P4: gate routing.** The gate traces run about 12–25 mm from U5 to Q1–Q6. Run each gate trace next to its return (SHx for the high side, GNDPWR for the low side), with the gate resistors at the FETs.
- [ ] **P5: motor sensor lead.** The guide drawing shows the motor's sensor header at about (+21, +20), but J5 is at about (−34, −20). The Hall/NTC lead has to cross the whole board. Check its length and routing with mech, and keep it away from the phase leads.
- [ ] **P6: input to bridges.** *10 Dec: C83/C84 are gone; the path is now J4 → R61 → Q8 (hot-swap, N46) → bus.* Give the J4 → R61/Q8 → bridge path wide copper on both outer layers, plus via strips into the inner planes.

### 🟡 Before ordering the board
- [ ] **P7: silkscreen.** DRC shows 245 silkscreen warnings. The "J5 ENC / NTC" label sits on top of U10, and the shunt and phase-pad labels overlap (they read "R1X4").
- [ ] **P8: antenna inside the housing.** The housing flange is Ø93 mm around the Ø90 mm board, so the BM78 antenna sits inside metal. The cover is plastic (lead, 2 Dec), so only the flange is metal. Test the range on the first board with the housing closed.

## PCB plan (new board)

The first layout was a Ø65 mm board that does not fit the actuator: its mounting holes miss the housing bosses, and it has no room for the power input, DC-link bank, regulators or Bluetooth. The board is being re-laid from scratch on an outline measured from the hip-pitch actuator CAD (`hip_pitch.stp`).

### Outline and mounting
- **Shape:** Ø90 mm circle, centred on the motor axis, with a **flat edge at +38.5 mm** on the gearbox side. The flat keeps 1.5 mm clearance to the series-elastic spring envelope (currently a placeholder in CAD).
- **Mounting:** 4 × M3 heat-set inserts in the rear-housing bosses at (±21.8, ±30.0) mm from the motor axis, M3 × 8 screws, Ø9 mm copper keep-out around each hole on the outer layers. All four bosses are the same height (the short boss in the CAD is a modelling error).
- **Stack-up:** 4 layers, 1.6 mm.
- **Housing features** (angles around the motor axis in the CAD frame): the motor phase leads come up at about −75° to −115°, the motor's sensor header sits near −45°, and the housing has a Ø15 mm cable notch on the gearbox side (0°). The draft outline with these marked is in `hardware/drafts/board_outline_v2.kicad_pcb`.

### Board setup (done 1 Dec)
- **Outline and holes:** Ø90 outline with the flat, H1–H4 with keep-outs, and guide drawings (housing, spring envelope, cable notch, phase-lead and sensor-header areas) are in `nexus_drive.kicad_pcb`. The old Ø65 outline, its three holes and its space-reservation drawings are removed.
- **Stack-up:** 4 layers, 1.6 mm, **2 oz outer / 1 oz inner** copper, ENIG finish (dielectric thicknesses are approximate; match the fab's stack-up when ordering). 2 oz halves the width a power path needs: about 6 mm instead of 12 mm for 20 A continuous on an outer layer (IPC-2221, 20 °C rise).
- **Rules:** minimum track and gap 0.2 mm everywhere (JLCPCB's 2 oz limit). No pad-to-pad violations: the 0.5 mm-pitch parts (MCU, DRV8353, MA702) still fit.

### Lessons from the first layout
The first layout was scrapped: every part is now off the board, in a staging area left of the outline, grouped by schematic sheet. What went wrong, so it does not happen again:
- **The outline was guessed** (Ø65, three holes) before the actuator CAD was measured, and the holes missed the housing bosses. Now the outline and holes come from `hip_pitch.stp`.
- **Parts were placed and routed before the schematic was finished.** The power input, DC-link bank and regulators did not exist yet, so their space was guessed with reservation boxes. Now: no placement in an area until its schematic is final.
- **Connectors were placed without knowing the cable exits**, plug clearance or part heights. Now: no edge connector until the mech team gives the cable directions and height limits.
- **Signals were routed before power and ground**, and the power nets were never routed. Now: power and ground first.
- **Copper and rules were not fixed before routing.** The tracks used 0.15 mm gaps, which 2 oz copper does not allow. Now: stack-up and rules are fixed first (done).
- **Process:** "Update PCB from Schematic" drops new parts at the cursor, and "Delete footprints with no symbol" removes mechanical parts unless they are marked board-only. H1–H4 are now board-only.

Good decisions worth reusing, but only after checking them against the new outline and the mech answers:
- **Two-sided assembly:** power stage, gate driver, shunts and phase pads on the front; MCU, CAN transceiver, MA702, crystal and sensing dividers on the back.
- **Power stage:** three half-bridge columns side by side, high-side FET above low-side, shunt below each and the phase pads at the end facing the motor phase leads.
- **DRV8353 (U5) above the bridges, with the MCU (U1) directly behind it on the back**, so gate, current-sense and SPI paths stay short. The GND–GNDPWR tie NT8 under U5.
- **U6** on the back on the motor axis.
- **Net classes:** Gate (0.384 mm tracks, 0.23 mm gap), HV (0.23 mm gap) and Current Sense, with all three phases assigned. Vias 0.6/0.3 mm. JLCPCB hole-spacing rule in `nexus_drive.kicad_dru`.

### Placement rules
- **U6 (MA702 encoder):** bottom side, exactly on the motor axis; the shaft magnet is about 5 mm below the board.
- **Connectors:** J3 (CAN) and J5 (sensors) at the edge facing the cable exit; J4 (XT60) where the battery lead can reach; J2 (SWD, vertical plug) where a probe cable fits with the cover off.
- **U10 (BM78):** antenna at the board edge, no copper on any layer under it, metal kept at least 15 mm away. Check the range with the actuator housing and cover fitted.
- **Power stage:** half-bridges, shunts and phase pads close to the motor phase leads; DC-link capacitors spread along the bridges; XT60, TVS and bulk capacitors between the input and the bridges.
- **Grounds:** place the power-input block next to the GND–GNDPWR tie (NT8), or move the tie (N26). Keep the GNDA star point quiet, away from switching currents.

### Steps
1. ✅ Replace the board outline and holes with the new outline and set the 4-layer 1.6 mm stack-up.
2. ✅ Update the PCB from the schematic: about 90 new parts, new footprints for J2, J3, FL1 and Y1, and J1 removed. Old routing deleted; all parts parked off the board.
3. ✅ Place the fixed parts first (U6, mounting holes, connectors, BM78), then the power stage and DC-link bank, regulators, gate driver and MCU, then the rest. **2 Dec: first full placement done**, all 228 parts on the board. **3 Dec: reviewed and tuned**, with no DRC errors and parity clean (only the 4 board-only holes, silkscreen and unrouted nets are reported).
   - **Front:** power stage in 3 columns between the lower screws, phase pads at the bottom; XT60, J3 and J5 on the left cable edge; BM78 at the top, with its antenna at the edge; DRV8353 above the bridges; 12 V buck on the right; brake provision (DNP) right of the bridges; status LEDs around H1, clear of the SWD plug (J2).
   - **Back:** U6 on the axis, MCU above it, DC-link ceramics and snubbers under the FETs, +5 V/+3.3 V bucks on the left.
   - **Kelvin net ties** sit under each shunt body, so the sense traces leave from the inner pad edges.
   - **3 Dec tuning:**
     - **MCU:** moved 3.5 mm up. Each 100 nF decoupling cap is about 2.7 mm from its VDD pin. A 2.5 mm ring around the MCU is kept clear for the fan-out vias.
     - **12 V buck:** the U7 feedback parts are on the opposite side from the switch node and L2.
     - **Phase-voltage dividers:** each sits complete at its phase pad on the back, so the 48 V switching end stays away from the MCU. Their 10 nF filter caps sit at the ADC pins.
     - **FET-temperature parts:** the pull-ups and filter caps are at the MCU; only the NTCs stay at the FETs.
     - **DC-link ceramics:** 36 caps in 3 rows, 3.3 mm pitch, with 2.5 mm via strips between the rows (upper strip V+, lower strip GNDPWR). Each cap is turned so the ends facing a strip share its net.
     - **Antenna:** an all-layer keep-out under the BM78 antenna. The library footprint only had one on F.Cu.
     - **BM78 supply:** U11 and its caps are next to BAT_IN.
     - **U8:** its input cap is at VIN.
4. Route power and ground planes first, then the gate drive and current sense, then the signals.
   - **Layout split (3 Dec):** only one person edits `nexus_drive.kicad_pcb` at a time, because it can't be merged.
     - **Power owner:** FETs, shunts and Kelvin ties, the DC-link caps (C39–C74), the hot-swap U13/Q8/R61 and the damper R67/C95–C102, C24–C26, gate resistors and diodes, the DRV8353 and its caps, U7 12 V buck, brake chopper, XT60.
     - **Comms/MCU owner:** MCU, CAN, encoders, BM78, U8/U9 bucks, sensing, LEDs.
   - **Fixed for everyone:**
     - the Ø90 outline and H1–H4;
     - the front heat-sink contact area (x ±17.6, y −27.2 to −8.4 mm from the motor axis), which holds only the FETs, NTCs and Kelvin ties;
     - the phase pads at the bottom edge, and all cables on the left edge;
     - U6 on the axis;
     - the antenna keep-out.
   - **Worth a look in the power area:**
     - C83/C84 are 12–22 mm from the bridges;
     - the U7 output cap C38 returns to PGND across the part;
     - the DRV8353 caps C18/C19 are 4.5–6 mm from their pins.
5. DRC, schematic parity and a review before ordering.

### Open questions for the mech team
- The final spring envelope and the external encoder positions and cable lengths.

## Getting started

### Requirements

- [KiCad](https://www.kicad.org/) **10.0** or newer. The project files use the KiCad 10 format and will not open in older versions.

### Opening the project

```bash
git clone https://github.com/varunsunkara15/Nexus_drive.git
cd Nexus_drive
```

Then open `hardware/nexus_drive.kicad_pro` in KiCad.

## Roadmap

- [x] Create the KiCad project and repository
- [ ] Define the specifications (battery voltage ✅, motor current, motor type)
- [ ] Choose the main parts (gate driver ✅, MOSFETs ✅, MCU ✅, shunts, encoder)
- [x] Draw the schematic (phase power section ✅, gate driver ✅, MCU pin connections ✅, CAN-FD ✅, encoders ✅, sensing ✅, logic supplies ✅, DC-link ✅, input protection ✅)
- [ ] Lay out the PCB
- [ ] Run design review, DRC and ERC
- [ ] Order and assemble the first prototype
- [ ] Bring up the board and write the firmware (FOC loop, communication)
- [ ] Test on a humanoid joint actuator

## Contributing

This project is under active development. Issues and pull requests are welcome. Please describe the change you're proposing, and why, before sending large design changes.

## License

No license has been chosen yet. Until one is added, all rights are reserved by the authors.
