# Nexus Drive

**Nexus Drive** is an open-hardware motor driver we are designing for a humanoid robot's joints.

The goal is a compact board that can sit near each joint actuator and drive its motor accurately and efficiently. It should also report back to the robot's main controller.

> **Status:** 🚧 Early development. Schematic complete in topology (power stage, DC-link bank, power input + TVS + logic supplies, gate driver, MCU, CAN-FD, encoders, sensing; ERC has 0 errors). Open items are listed in the reviews below. PCB: all parts are placed, including the power input, DC-link bank and logic supplies (6 Dec 2026). Control signals are partly routed; the power section is not routed yet and has no copper pours.

---

## Repository layout

```
Nexus_drive/
├── hardware/                     KiCad 10 project (open nexus_drive.kicad_pro)
│   ├── nexus_drive.kicad_pro     Project file
│   ├── nexus_drive.kicad_sch     Root schematic sheet
│   ├── gate_driver.kicad_sch     DRV8353S gate driver and support parts
│   ├── h_bridge.kicad_sch        One half-bridge (MOSFETs, shunt, phase output), used 3× for phases A/B/C
│   ├── current_sense.kicad_sch   RC filters on the current-sense amplifier outputs
│   ├── stm32g474.kicad_sch       STM32G474METx MCU, wired to the pin plan
│   ├── can_fd.kicad_sch          TCAN1042GV CAN-FD transceiver and bus connectors
│   ├── encoders.kicad_sch        On-board MA702GQ encoder and external SPI encoder connectors
│   ├── sensing.kicad_sch         Bus and phase voltage dividers, FET and motor temperature inputs
│   ├── nexus_drive.kicad_sym     Project symbols (TCAN1042GV, MA702GQ, EMI filter)
│   ├── nexus_drive.kicad_pcb     PCB layout (placed, partly routed)
│   ├── fp-lib-table, sym-lib-table   Project library tables
│   └── lib/                      Project-local symbol and footprint libraries (moteus)
├── firmware/
│   └── Comms Component Selection.ioc   STM32CubeMX pin assignment for the MCU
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
| Overvoltage protection | Input TVS, bulk capacitor, 100 V ceramic DC-link bank, anti-spark connector |
| Encoder interface | 3 × SPI: on-board MA702GQ magnetic encoder, 2 external connectors |
| Communication | CAN-FD (TCAN1042GV), two daisy-chain connectors |
| Board dimensions | TBD |

### Note: bulk capacitance on the battery bus

The power stage in this repo has **no bulk / DC-link capacitor bank yet**. It is owned by another team member and must be added before the board is built. The reference design (moteus x1) uses 36 × 4.7 µF 100 V ceramics. A **bulk electrolytic (or tantalum) capacitor** at the power input may also be needed. Reasons:

- **Hot-plug ringing:** a bank of only ceramics has very low ESR. Together with the battery cable's inductance, it can ring up to ~2× the battery voltage when the battery is plugged in (~100 V on a 50.4 V pack), above the 80 V MOSFET rating. An electrolytic's higher ESR (≈ 0.05–0.1 Ω) damps this ringing.
- **Ceramics lose capacitance under DC bias:** 100 V X7R ceramics keep only about 30–50 % of their rated value at 50 V, so the real bus capacitance is much lower than the printed value.
- **Regen and load steps:** a larger capacitor absorbs some regenerative braking energy and supplies current during fast load changes, reducing bus voltage swings.

Guidance: rated **80 V or higher** (63 V is the bare minimum), capacitance several times the effective ceramic bank (e.g. 330–470 µF total), ESR ≈ 0.05–0.1 Ω, placed between the input connector and the half-bridges. **Tantalum is not recommended at this voltage:** tantalums need ~2× voltage derating (a >100 V part is hard to find), and they tend to fail short-circuit, which is a fire risk on a stiff 12S3P pack. Aluminium electrolytic or hybrid polymer is the safer choice. See [docs/power-stage.md](docs/power-stage.md) for the full overvoltage-protection requirements.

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
- [x] **N4: stop routing until N20–N23 are drawn.** Done: the parts are placed (see the 6 Dec placement notes below) without moving any routed part. The PCB is already routed (147 connections left), but the input connector, bulk capacitors and three regulators need space near the power stage and the ground tie. Adding them now will move parts that are already routed.
- [x] **N3: FL1 (TDK ACT1210D) pinout verified.** The TDK datasheet gives windings 1–4 and 2–3, which matches the symbol and footprint (pads 1/2 on one side, 4/3 on the other).

### 🟠 Should fix
- [ ] **N24: C20 (DVDD, 1 µF) returns to `GNDPWR`.** The DRV8353 datasheet places the DVDD capacitor to **AGND** (`GND` here). Move it to `GND` next to pin 25.
- [ ] **N11 (rest):** the DRV8353 VREF (pin 24) still runs from `+3V`, while the ADC reference is `+3VA`. Calibrate the current-sense offsets at startup with the gates off, or move VREF to `+3VA`.
- [ ] **N12 (rest):** the PTCs take hundreds of milliseconds to trip. A hard short on an encoder cable can still pull `+3V` down long enough to reset the MCU. That's acceptable for now. A separate small LDO for the encoder ports would remove it.
- [ ] **D7:** the value is only "ESD 5V bidir". Pick a real part number so the BOM can be made.
- [ ] **N9, N10 and N13 are carried over and still open:** current-sense gain per motor (gain 40 = ±70 A, gain 20 = ±140 A with the 0.5 mΩ shunts); gate-drive budget against PWM frequency; thermal design for the over-spec rating.

### 🟡 Housekeeping
- [ ] **N8:** the HC-05 needs a cable or socket, since J1 is a male header. Use it as a bench link only.
- [ ] **N15:** the U6 footprint still differs from the library copy (1 DRC warning). Update it, or note why it's custom.
- [ ] **N17 (rest):** match the SWD header to your programmer. Check that the 12 pF crystal caps suit the new 3225 crystal's load capacitance.
- [ ] **N18:** consider split CAN termination (2 × 60 Ω + about 4.7 nF to GND).
- [ ] **N19:** commit the literature review (moteus, ODrive, ODESC, ODRI) to `docs/`.
- [x] The status line at the top of this README is up to date.

**Most important now:** N27 (regen) and the PCB items P1–P3 in the 6 Dec placement notes below.

## Power input and RO100 KV55 Standard check (25 Nov 2026)

Motor: CubeMars **RO100 KV55 Standard**, the version with Hall and temperature sensors (48 V, 4 N·m / 20 A rated, 12 N·m / 62 A peak, 143 mΩ and 137 µH phase-to-phase, 21 pole pairs, no-load ≈ 2550 rpm, rotor inertia ≈ 8700 g·cm², 710 g). This board has no Hall inputs; the MA702 encoder gives the rotor angle, so the motor's Hall wires stay unconnected.

**Works with the motor:** electrical frequency ≤ 893 Hz (34 PWM periods per cycle at 30 kHz); ripple ≈ 3.9 A p-p at 30 kHz; gain 40 gives ±70 A (40 mA/LSB) over the 62 A peak; DC input ≈ 19 A at rated and ≈ 37 A for 12 N·m at 1000 rpm, within XT60 ratings; FET conduction ≈ 2.4 W at rated current; VBUS range 73 V.

- [x] **N25: logic supplies start at very low input voltage.** Fixed: R51 (3.32 MΩ) / R52 (140 kΩ) divider on MAX17760 EN/UVLO, so the supplies turn on at ≈ 30 V (V_th 1.215 V) and stay off during PDB precharge. EN sees ≈ 3.2 V at 80 V (abs max 26 V).
- [ ] **N26: ground tie location.** moteus ties GND to GNDPWR at the power input; here NT8 sits under the DRV8353. The 12 V buck's output caps (C80, C81) return to GND, so its switching current flows through NT8. Place the power-input block right next to NT8, or move the tie.
- [ ] **N27: regen.** The rotor alone stores ≈ 31 J at 2550 rpm. The bus (≈ 270 µF) can absorb only ≈ 0.14 J between 50.4 V and 60 V. If the battery or PDB disconnects while the joint is braking, the bus will pump past 80 V within milliseconds. Limit regen current in firmware using VBUS, apply the "short the motor" strategy on overvoltage, and decide on a brake chopper.
- [ ] **N28: pick MPNs** for C83/C84 (≥ 80 V, ESR ≈ 0.2–0.4 Ω, 10 × 10 mm).
- [ ] **N30: confirm the motor's temperature sensor.** The RO100 KV55 Standard has a built-in temperature sensor on its Hall/temperature lead (30 AWG), but CubeMars doesn't publish its type. Measure it (≈ 10 kΩ at 25 °C and falling when warm = 10 k NTC, which matches R35) or ask CubeMars, get its B-value for the firmware, and identify its two wires so they go to J5 pins 13/14.
- [x] **N29: +3.3 V / +5 V budget.** U8 and U9 changed from TPS629203 (0.3 A) to **TPS629206DRLR (0.6 A)**, so both external encoder ports can draw their full 100 mA (worst case ≈ 310 mA on 3.3 V, ≈ 340 mA on 5 V). TI lists it as pin-to-pin compatible: same SOT-583 footprint, same VSET and MODE/S-CONF tables (R46 80.6 k = 5 V, U9 FB/VSET open = 3.3 V, R48 unchanged; R44 later changed to 52.3 k so U8 also runs forced-PWM at 2.5 MHz, keeping its ripple out of the ADC band), and DFE252012PD-2R2M (2.8 A) is on its recommended inductor list.

## PCB placement: power input, DC-link and logic supplies (6 Dec 2026)

All 68 new parts are on the board. Nothing that was already placed or routed moved. DRC: 0 errors (silkscreen warnings only); 253 connections are still unrouted.

| Block | Side | Where |
|---|---|---|
| J4 XT60PW-M | Top | Bottom edge, between phase pads X1 and X2. The body hangs ≈ 5 mm past the board edge, so battery and phase wires leave on the same side. |
| D10 TVS | Top | Just above J4, under shunt R14 |
| C83/C84 bulk (10 × 10.5 mm) | Bottom | Left edge, under phase A |
| C39–C74 DC-link ceramics | Bottom | Around the half-bridges, wherever the MCU, CAN parts and MA702 left space |
| U7 12 V buck, L2 | Bottom | Right edge, near the DRV8353's +12 V input |
| U8/U9 5 V and 3.3 V bucks, L1/L3 | Bottom | Upper left, near the MCU |
| J6 + D11 bench 5 V input, TP1–TP3 | Top | J6/D11 upper right; test points near the bottom edge |

**Next:**
- [ ] **P1: mechanical check.** C83/C84 are 10.5 mm tall on the motor side (the same side as the MA702). Confirm the clearance to the motor or housing at the board's outer edge. Also check that the XT60 overhang fits the housing.
- [ ] **P2: power planes.** There are no copper pours yet. The scattered DC-link ceramics only work once V+ and GNDPWR planes join them to the half-bridges. Add those planes, then route the regulators.
- [ ] **P3: N26 is still open.** NT8 (the GND–GNDPWR tie) is still under the DRV8353; it did not move to the power input.
- [ ] **P4: 3D models.** J4's model file (`AMASS_XT60PW-M…Horizontal.step`) isn't in the KiCad 10 library, and U7–U9, L1–L3 have no model. Add them so the 3D clearance check is meaningful.
- [ ] **P5: silkscreen.** References of the small new parts are hidden; about 60 warnings remain where existing labels overlap the new caps.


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
- [ ] Lay out the PCB (placement ✅, control routing ✅, power routing and planes)
- [ ] Run design review, DRC and ERC
- [ ] Order and assemble the first prototype
- [ ] Bring up the board and write the firmware (FOC loop, communication)
- [ ] Test on a humanoid joint actuator

## Contributing

This project is under active development. Issues and pull requests are welcome. Please describe the change you're proposing, and why, before sending large design changes.

## License

No license has been chosen yet. Until one is added, all rights are reserved by the authors.
