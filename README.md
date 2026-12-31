# Nexus Drive

**Nexus Drive** is an open-hardware motor driver we are designing for a humanoid robot's joints.

The goal is a compact board that can sit near each joint actuator and drive its motor accurately and efficiently. It should also report back to the robot's main controller.

> **Status:** 🚧 Schematic complete and reviewed (9 Dec 2026, ERC 0 errors); PCB placement done. Logic-side routing done up to the MCU ↔ DRV8353 bus (20 Dec); the power owner routes the rest. See [docs/pcb-routing-handoff.md](docs/pcb-routing-handoff.md) and [Open items](#open-items-10-dec-2026).

---

## Repository layout

```
Nexus_drive/
├── hardware/                     KiCad 10 project (open nexus_drive.kicad_pro)
│   ├── nexus_drive.kicad_pro     Project file
│   ├── nexus_drive.kicad_sch     Root schematic sheet
│   ├── power_input.kicad_sch     XT60 input, TVS, bus RC damper, +12 V / +5 V / +3.3 V supplies
│   ├── bulk_capacitance.kicad_sch  DC-link ceramic bank (36 × 4.7 µF 100 V)
│   ├── gate_driver.kicad_sch     DRV8353S gate driver and support parts
│   ├── h_bridge.kicad_sch        One half-bridge (MOSFETs, shunt, phase output), used 3× for phases A/B/C
│   ├── current_sense.kicad_sch   RC filters on the current-sense amplifier outputs
│   ├── stm32g474.kicad_sch       STM32G474METx MCU, SWD, status LEDs, BM78 Bluetooth
│   ├── can_fd.kicad_sch          TCAN1042GV CAN-FD transceiver, CAN IN J3 + CAN OUT J10, termination switch SW1
│   ├── encoders.kicad_sch        J9 header to the stacked encoder board, and the external sensor connector J5
│   ├── sensing.kicad_sch         Bus and phase voltage dividers, FET and motor temperature inputs
│   ├── comms-mcu-review.md       Comms/MCU reference: pinouts, part choices, CAN bus load, firmware notes
│   ├── nexus_drive.kicad_sym     Project symbols (TCAN1042GV, MA702GQ, EMI filter)
│   ├── nexus_drive.kicad_pcb     PCB layout (being redesigned, see PCB plan)
│   ├── encoder_board/            MA702GQ encoder board that bridges the shaft end (own KiCad project)
│   ├── fp-lib-table, sym-lib-table   Project library tables
│   └── lib/                      Project-local symbol and footprint libraries (moteus)
├── firmware/
│   ├── nexus_drive.ioc           STM32CubeMX pin and clock configuration (CMake project)
│   ├── CMakeLists.txt, CMakePresets.json   Build: presets Debug/Release (drive) and Nucleo (NUCLEO-G474RE)
│   ├── Core/                     main.c (CubeMX) + own code: status LED driver, NUCLEO support
│   └── Drivers/                  STM32G4 HAL and CMSIS (copied by CubeMX, only the files used)
├── sim/                          ngspice hot-plug simulations and results
├── docs/
│   ├── power-stage.md            Power stage design notes
│   ├── pcb-routing-handoff.md    PCB routing state, fixed items, plan and open problems (20 Dec)
│   ├── usb-adapter-notes.md      Drive-side items from the USB-CAN adapter work
│   ├── lcsc-parts.md             LCSC numbers, stock and replacements for both boards (31 Dec)
│   ├── firmware-plan.md          Firmware steps 2-9: what each step contains, what blocks it (23 Dec)
│   └── review-history.md         Older schematic reviews and layout history (closed items)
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
| Continuous / peak phase current | First motor RO100 KV55: 20 A rated / 62 A peak; sensed to ±70 A (gain 40) |
| Microcontroller | STM32G474METx (LQFP-80, 170 MHz Cortex-M4) |
| Gate driver | TI DRV8353S (SPI-configured, integrated current-sense amplifiers) |
| MOSFETs | 6 × onsemi FDMT80080DC (80 V, 1.35 mΩ) |
| Current sensing | 3 × 0.5 mΩ low-side shunts, DRV8353 amplifiers |
| Overvoltage protection | Input TVS, 100 V ceramic DC-link bank with RC damper, hardware OV comparator trip. Inrush handled by the PDB precharge; never hot-plug (N46). No tall capacitors. |
| Encoder interface | 3 × SPI: MA702GQ magnetic encoder on a small board bridging the shaft end (J9 + M2 standoff), 2 external connectors |
| Communication | CAN-FD (TCAN1042GV), daisy chain through J3 (in) and J10 (out), JST GH 4-pin, ODrive S1 pinout, Bluetooth (BM78) |
| Board dimensions | Ø90 mm round with a flat edge on the gearbox side, 4 × M3 mounting holes (see [PCB plan](#pcb-plan-new-board)) |

### Power-up rule: always precharge, never hot-plug

⚠️ The board has **no tall bulk capacitors** (lead's decision, N46). As on moteus x1, the battery bus is only the 36 × 4.7 µF ceramic bank plus a small RC damper. Ceramics have almost no internal resistance, so if the XT60 is plugged into a **live** battery, the battery lead and the ceramics ring like a spring and the bus overshoots to **about 81–86 V**. That is above the 80 V MOSFET rating and can destroy the board.

- **Every power-up goes through the PDB precharge**, which charges the bus slowly so it can't ring.
- **Never plug or unplug the XT60 while the bus is live.**
- The 12 V buck (U7) starts at about 30 V, so the logic stays off during most of the precharge (N25).
- This rule is part of the robot's assembly and operating procedure.

## Open items (10 Dec 2026)

Older reviews and their closed items are in [docs/review-history.md](docs/review-history.md).

### Pending before ordering (31 Dec 2026)

**Not ready to order.** The schematic is signed off, but the main board routing is about half done. This is the short list; details are in the items further down. Counted on `main` at `47b9a98` with `kicad-cli pcb drc --refill-zones --severity-all`: **207 unconnected, 1 clearance error (RT1)**. ERC: 0 errors, 12 warnings. Encoder board: fully routed, 0 errors.

**Main board routing**
- [ ] **Power side (power owner):** battery input and V+/GNDPWR, gate drive, current sensing, U7 12 V supply, brake chopper, damper.
- [ ] **Logic side (owner to be agreed; with the power owner since 20 Dec):** the 7 PWM/GATE_EN lines from U1 to U5, encoders, Bluetooth, LEDs, SWD, CAN_TX/RX/STB and TEMP_MOTOR.
- [ ] **RT3 (comms/MCU owner's OK needed):** connect C18 and U5.25 (GND). This needs the nFAULT via moved, to about (23.65, 4.35).
- [ ] **RT1:** choose the fix for the C77.2 → U7.2 clearance error.

**Mech answers**
- [ ] **M1:** shaft height and magnet. Blocks the encoder board order.
- [ ] **M2:** Ø22 mm hole and heat-sink area. A change here can undo finished power routing, so it is needed early.
- [ ] **M3 (P12):** clearance and access on the back side.
- [ ] **P10:** height of D6 under the heat-sink gap pad.

**Parts**
- [ ] **SW1:** use Nidec Copal CHS-01TB (LCSC C2680613) and change the footprint to `SW_DIP_SPSTx01_Slide_Copal_CHS-01B_W7.62mm_P1.27mm`; the present footprint fits no real part (U9 in [docs/usb-adapter-notes.md](docs/usb-adapter-notes.md)). SW1 is also set to **"Exclude from BOM"** in `can_fd.kicad_sch`, so it would not be ordered or fitted. Clear that setting.
- [x] **FL1:** changed to TDK ACT1210-510-2P-TL00 (LCSC C95572) on 31 Dec. Same land pattern.
- [ ] **LCSC numbers:** found for every part that has an MPN; list, stock and replacements are in [docs/lcsc-parts.md](docs/lcsc-parts.md) (31 Dec). Still to do: enter them in both schematics. J9/J1 wait for M1.
- [ ] **Stock problems (31 Dec):** U1 STM32G474MET6 has **0** at JLCPCB and D10 SMBJ51D has **0**; Q1–Q6 are enough for 3 boards, U10 (BM78) for 5, U7 for 28. Suggestions are in the same file.
- [ ] **TH1/TH2: wrong size.** CMFB103F3950FANT is an 0805 part on an 0603 footprint. Change to SDNT1608X103F3950FTF (C279936), 0603 with the same 10 kΩ / B 3950.
- [ ] **N50:** check the J3/J10 pinout against a real ODrive S1.

**Final checks**
- [ ] Silkscreen clean-up (about 320 warnings), R64 position, J10 footprint refresh.
- [ ] 0 unconnected and 0 violations, schematic parity clean, lead review, then Gerbers, BOM and pick-and-place files.

### Repo housekeeping (checked 31 Dec 2026)

**Out-of-date documents**
- [ ] `hardware/comms-mcu-review.md` is behind the design:
  - termination is SW1, not JP2;
  - Y1 is YXC X322516MLB4SI with 12 pF load caps, not Abracon with 10 pF;
  - J3 is the 6-pin PH connector there; it is now J3 + J10, 4-pin GH;
  - the MA702 is on the encoder board, not U6 on the main board;
  - VREF is on +3VA, not +3V;
  - the overvoltage trip is 53–54 V, not 56–58 V;
  - CAN data rate is 2.5 Mbit/s, not 5 Mbit/s.
- [ ] `hardware/CHANGES.txt` and `CHANGES_connectors.txt` describe connectors and jumpers that no longer exist (8-pin J3, 12-pin J5). Move them to `docs/review-history.md` or delete them.
- [ ] Two text notes in `stm32g474.kicad_sch` still name `STM32G474 Pinout.ioc`; the file is now `firmware/nexus_drive.ioc`.

**Duplicate or misleading files**
- [ ] The top-level `lib/` folder is an old copy of `hardware/lib/`. Both KiCad projects use only files under `hardware/`. Delete `lib/`.
- [ ] `sim/run_sims.py` (hot-plug part), `sim/results.md` and `sim/out/` come from the model with the TVS reversed (E4 = S5). Mark them as superseded or remove them.

**This README**
- [ ] Items to close or merge: "R61 damper overheats" (done as E1), P11 (answered by E2), and the pairs M1/S1, M2/S2, M3/P12, E4/S5.
- [ ] S1 still says the planned magnet is Ø8 × 3 mm; M1 says that one does not fit and asks for Ø6 × 1.5 mm.
- [ ] Coordinates use two conventions. The heat-sink area in M2 (y −30.2 to −11.4) has **+y up**, as in the CAD; the PCB positions (FETs at y +16 and +25.5, H5, J9) have **+y down**, as in KiCad. Use one, or say which each time. Mech should read M2 as +y up.
- [ ] No licence is chosen yet, although the introduction calls the project open hardware.

**Branches**
- [ ] The `firmware` branch (CAN protocol v1 draft, 22 Dec) still has to be merged into `main`. The comms owner's firmware steps 1, 2, 7 and 8 were merged on 31 Dec. The protocol draft proposes our own protocol as the answer to U8, while `docs/firmware-plan.md` recommends starting with ODrive CANSimple. Agree on one with the lead, then update the plan.

### Open questions for other teams (13 Dec 2026)

**Read this if you are on the mech team or the power side (or their AI assistant).** These questions are not being sent by message; please answer them in the repo or to the comms/MCU owner. Each one says what it blocks.

**For the mech team**
- [ ] **M1 (S1): shaft-end height and magnet. Blocks the encoder board order.**
  - **Need:** (1) how far the shaft end sticks out above the main board's top surface, nominal ± tolerance and axial play; (2) confirm a **Ø6 × 1.5 mm, diametrically magnetised N35 or N52** magnet in the shaft's Ø6.1 × 1.5 mm top pocket. The earlier Ø8 × 3 mm magnet does not fit that pocket.
  - **Why:** the MA702 needs 45–100 mT (30 mT minimum). With the small magnet, that means a magnet-to-chip gap of **≈ 1.5–2.5 mm, best ≈ 2 mm** (estimate: ≈ 61 mT at 2 mm, ≈ 37 mT at 3 mm, ≈ 23 mT at 4 mm, too weak). The gap is set by the M2 standoff under the encoder board, and the J1/J9 stacking header must be the same height, so neither part can be chosen without the shaft height.
- [ ] **M2 (S2): shaft hole and heat-sink area.** Is a **Ø22 mm hole** enough for the Ø20 mm shaft (runout, bearing, anything rotating near the board)? The heat-sink contact area moved 3 mm with the power stage: it is now **x ±17.6, y −30.2 to −11.4 mm** from the motor axis (front). Can the housing pad match? If the hole must grow, the power stage moves again.
- [ ] **M3 (P12):** back-side clearance and access. See [Requests from the lead](#requests-from-the-lead-12-dec-2026).
- [ ] **M4 (14 Dec): cable access on the left board edge (not blocking).** J5 and the CAN connectors J3/J10 (JST GH, side-entry) face outward at the left edge, at CAD angles about 134–194°. The GH plugs stick out about 6 mm past the connector face, but the Ø93 flange leaves only about 1.5 mm around the Ø90 board. The housing needs an opening or pocket in the wall there, or the actuator layout shifts to give that clearance. The only cable notch drawn so far (Ø15) is on the flat +x side. The PCB stays as it is; mech adapts.

**For the power owner (and the lead)**
- [x] **E1: R61 (damper resistor) overheats.** *Done 14 Dec (comms/MCU owner, schematic): R61 is now R61–R64, 4 × 0.39 Ω 1 W 2512 in parallel = 0.0975 Ω, 4 W. Same resistance, so all sim results still hold; ≈ 0.25 W each at 20 A. Place all four in the damper corner when routing. Check LCSC stock for RL2512FK-070R39L.* R61 sits across the ceramic bank, so it carries part of the PWM ripple all the time, not only during transients. With the real 3-phase SVPWM current (sim C2), the 0.1 Ω 1 W 2512 dissipates **≈ 0.9–1.1 W at 20 A** and **≈ 8–11 W at 62 A peak** (15–20 kHz), and ≈ 5 W at 62 A with 30 kHz.
  - **Options:** several 2512s in parallel (e.g. 4 × 0.39 Ω) or a higher-power part; a higher PWM frequency; a limit on continuous current.
  - **Question:** how long does the joint run at high current (continuous current, and how long the 62 A peaks last)? That sets how much power R61 needs.
  - Damping is best at R ≈ 0.3 Ω (sim C1), but that does not reduce the heat.
- [x] **E2 (P11): damper size, answered by sim C3. Kept at 8 caps (14 Dec).** More damper capacitors lower the hot-plug peak (1 µH lead: 79.4 V with 8 caps, 73.1 V with 16, 68.5 V with 24) but **make R61 hotter** (20 A: 0.86 → 1.46 → 1.77 W). The precharge rule already covers hot-plug, so the suggestion is to keep 8 caps and fix R61's power (E1). Capacitance at 50 V is an *assumption* (≈ 40 % of nominal); swap in the Murata DC-bias values if you have them.
- [ ] **E3: precharge design rules from sim A** (for whoever designs the PDB precharge): see *Precharge* under Team / system below.
- [ ] **E4 (S5):** `sim/run_sims.py` has the TVS reversed, so its hot-plug numbers are wrong. Use `sim/run_sims_dec.py` (TVS correct) for hot-plug results; fix or retire the old case.

**PCB (power owner)**
- [x] **Inner planes (17 Dec), agreed with the comms/MCU owner:**
  - **In1:** the GNDPWR plane's top edge is 4 mm lower at the far left (x < −28 mm, y +9.5 mm instead of +5.5 mm), so the CAN connectors sit over GND. J4's GNDPWR pin is still on GNDPWR.
  - **In2:** a GND plane under the logic half only, the same outline as In1 GND (nothing over In1 GNDPWR).
  - **In2 sense channel:** a 3.5 mm keep-out for pours, for the comms owner's VPH_A/B/C, TEMP_FET_HS/LS and BRAKE_PWM traces. It crosses the ground split next to NT8 (x +12.5 to +16 mm, from y −1 to +34.5 mm), then runs left along y +31 to +34.5 mm to x −10 mm, just above the phase dividers. Tracks and vias are allowed inside.
  - **20 Dec: both In2 sense-channel keep-outs were removed** (comms owner). BRAKE_PWM now runs in the MCU ↔ U5 bus. VPH/TEMP/GNDA still need a path; see RT2 below and the handoff file.
  - **Leg added 18 Dec (comms owner):** TH1/TH2 (y +16 and +25.5) were outside the channel. A second 3.5 mm In2 keep-out now runs from them down to the channel, at x −8 to −4.5 mm, y +14 to +31 mm, with the same settings. TEMP_FET_HS/LS and their GNDA return reach the channel there, and cross the ground split only beside NT8. GNDA also runs inside the main channel, next to the VPH lines.
  - The rest of In2 under the power stage is free for the power owner.
- [x] Run *Update PCB from Schematic*. *Done 10 Dec: parity clean.* Removed: C83, C84. Added: C91 (N44), damper R61 + C92–C99. Net changes: R50, C80, C81 → GNDPWR (N45); U5 pin 24 and C18 → +3VA (N47).
- [x] **Run *Update PCB from Schematic* again for the 14 Dec schematic changes.** *Done 14 Dec.* Old 6-pin PH J3 deleted. J3/J10 (GH) placed on the left edge between J5 and J4 (XT60), r = 41 mm, at 173° and 187°. SW1 is on the back, 4 mm from R3 (short termination stub). R65 is on the front, between the J3/J10 pin-4 pads. R62 and R63 are on the back, next to C92–C99. DRC: no shorts, courtyard, clearance or parity errors from these parts.
- [ ] **R64 is 19 mm from R61, at (28.75, 23) on the back.** The P9 vias leave no closer free 2512 spot. It works electrically (all four resistors are in parallel), but it needs a V+ track and a C92-node track. Power owner: move it closer if the P9 via cleanup frees space.
- [ ] **J10 shows `lib_footprint_mismatch` in DRC.** Only a rounding effect of the −83° placement; the copper matches the library. Clear it with *Update Footprints from Library* on J10 (keep its position).
- [ ] Silkscreen tidy-up for the new parts: the R65 reference overlaps J3/J10 silk; the SW1 reference overlaps R3; the R62/R63 references sit on C94/C96/C98 pads.
- [x] Place C91 next to U5 pin 3, and the damper next to the ceramic bank with a short V+/GNDPWR loop. *Done 10 Dec, both on the back: C91 under U5, 1.2 mm from pin 39 (GNDPWR) and 4.2 mm from pin 3 (VM). The damper (R61, C92–C99) is on the right edge beside U7, just above the right-hand DC-link group (C42–C46, C74); there was no room beside the main bank. Not routed yet.*
- [ ] P3–P7 routing items (current-sense, gates, motor sensor lead, input path, silkscreen): see the [PCB placement review](#pcb-placement-review-4-dec-2026).
- [x] **N42:** route `BRAKE_PWM` over a solid ground plane from PB0 to U12; U12 stays next to Q7. *Done 20 Dec: on In2 in the MCU ↔ U5 bus, then south (between In1 GNDPWR and the B DC-link pours) to R60.1 and U12.6.*
- [x] **Logic-side routing, 18–20 Dec (comms/MCU owner).** It covers:
  - MCU decoupling, the crystal, and the U8/U9 encoder buffers.
  - The rails band (+12V/+5V lanes over the shaft hole on F); +3V comes from the In1 island.
  - CAN.
  - The MCU right column and sense cap row.
  - The U5 fan-out.
  - The 10-line MCU ↔ U5 bus on In2: SPI, CURR_A/B/C, +3VA, BRAKE. R17–R19 sit next to U5.

  Main board DRC (`kicad-cli pcb drc --refill-zones`): 1 violation (RT1), 207 unconnected (21 Dec, after P9, RT2 and RT3; was 251). Details, fixed items and the plan for the rest are in [docs/pcb-routing-handoff.md](docs/pcb-routing-handoff.md).
- [ ] **Rest of the routing: power owner (from 20 Dec).** Follow the plan in the handoff file. The comms/MCU owner moves to firmware.
- [ ] **Changes made in the power area while routing; please check:**
  - 19 Dec: C91 → (17.7, 3.4), C23 → (13.25, 0.6), R45 → (19.25, −2.05). The C77 GND via was removed (C77.2 → U7.2 on F). U7's EP via moved into the EP. The +12V tail was rerouted outside the H5 standoff keep-out.
  - 20 Dec: a dead GNDPWR F stub at (24.81, 6.62–7.42) was deleted (its via is kept). The U5 pin-39 track is now 0.2 mm wide from the pad tip.
  - Courtyard fixes: R53 → (−2.9, −19.85), C13 → (1.5, −12.0), TP13 → (6.6, −11.65).
- [ ] **RT1 (DRC):** the C77.2 → U7.2 GNDPWR track is 0.284 mm from U7.3 (rule "HV copper spacing" wants 0.3). A Power-class track cannot enter a 0.5 mm-pitch pin and keep 0.3 mm from both neighbours. Choose one: a rule exception for pin entry, another C77 ground tie, or a DRC exclusion.
- [x] **RT2:** decide the VPH/TEMP/GNDA path before pouring In2 under the power stage. In2 near the bus is full; constraints are in the handoff file.
  *Done 21 Dec (power owner): routed on In2, 0.2 mm tracks, DRC clean.*
  - **East:** VPH_A, VPH_B and GNDA run as one 0.5 mm-pitch bundle down the east side (x ≈ 29–33). The bundle passes between the GNDPWR vias at y +7.4 and the J7 V+ pin, then turns west along y ≈ +33. VPH_C runs on its own just outside the bundle.
  - **Divider end:** VPH_A/B pick up R29/R30 and R33/R34 through vias at y +31. VPH_C has one via at R37 and one at R38, joined on In2. GNDA has vias at R38.2, R34.2 and R30.2.
  - **West:** TEMP_FET_HS, TEMP_FET_LS and GNDA run west of the shaft hole (x −12 to −18) down to TH1/TH2. The thermistor vias sit between the B DC-link cap pads.
  - **MCU end:** the TEMP filter parts (R27, R31, C32, C34, C35) are hooked up on B, with short In2 hops where B is full.
  - **GNDA star:** GNDA is one tree. It meets GND only at NT1, which moved to (−7.0, −14.55) on B, by C35 and C11's GND via. The east and west GNDA join on B over the north side of U1. The two lanes are not joined at the dividers, so there is no ground loop.
  - **Keep In2 clear:** don't pour In2 under the power stage over these lanes.
- [ ] **RT3:** R12, R13, FB1, C11, C12, NT1 and JP3 are still parked outside the board, and C18 and U5.25 (GND) are not connected. Place them before ordering.
  *21 Dec (power owner): all 7 parts are placed and connected, DRC clean.*
  - **Placed:** R12/R13 on F under U1. FB1 and C11 on F by the FB1 +3VA via. C12 on B at (−20.75, −14). NT1 as in RT2. JP3 on F at (−8.0, −26.0), tied to TP6/EAN and GND.
  - **Still open: C18 and U5.25.** Pin 25 sits between the +3VA and nFAULT F tracks at 0.5 mm pitch. The via column at x 23 and R17–R19 leave no via spot. The fix needs the MCU ↔ U5 bus-end vias moved, e.g. the nFAULT via to about (23.65, 4.35) with an In2 reroute. That is the comms/MCU owner's bus, so it needs their OK.
  - **TEMP_MOTOR is not routed yet:** R39 ↔ R35 ↔ C35 ↔ U1.34.
- [ ] **RT4:** if MCU pins are swapped to ease routing, update `firmware/nexus_drive.ioc` (then regenerate the code in CubeMX) and tell the comms/MCU owner (firmware uses the current pinout).
- [ ] **N26:** confirm on the PCB that no switching current crosses NT8. U7 is now fully on GNDPWR (N45), so this should be closed after routing.
- [ ] **P10–P11** (D6 height, damper sizing): see the [PCB review](#pcb-review-12-dec-2026). P9 done 21 Dec.
- [ ] **N50, N51, P12** (two CAN connectors like ODrive S1, termination switch, back-side clearance with mech): see [Requests from the lead](#requests-from-the-lead-12-dec-2026).
- [ ] **R61 damper overheats:** see E1 and E2 in [Open questions for other teams](#open-questions-for-other-teams-13-dec-2026).

**Team / system**
- [ ] **Precharge (N46):** the lead is sorting out the system precharge (10 Dec). Whatever is used, the plug-in order is: drives into the PDB first, battery last; battery off before unplugging a drive. See [Power-up rule](#power-up-rule-always-precharge-never-hot-plug).
  - Results from sim A (13 Dec) for the precharge design:
    - Close the main contact **on voltage (V+ above ≈ 45 V), not after a fixed time**. Closing at ≈ 32 V spikes the bus to ≈ 61 V.
    - Each drive's logic turns on at ≈ 30 V and draws current through the precharge resistor. With 8 drives on one precharge, 22 Ω stalls at ≈ 35 V, so keep it at **≤ 5 Ω** for 8 drives.
    - Resistor duty: ≈ 0.13 J per drive (≈ 1 J for 8), and ≈ 500 W for a moment at 5 Ω. It needs a pulse-rated part.
- [ ] **Mech:** the magnet and shaft height (M1), the hole and heat-sink area (M2), the spring envelope, and the external encoder cable lengths (P5). See [Open questions for other teams](#open-questions-for-other-teams-13-dec-2026).
- [ ] **Shaft through-hole (S1–S5):** see [Shaft through-hole rework](#shaft-through-hole-rework-910-dec-2026).

**Simulation (comms/MCU owner, KiCad's built-in ngspice, `python sim/run_sims_dec.py` → [sim/results_dec.md](sim/results_dec.md))**
- [x] (a) Normal power-up through the PDB precharge: ✅ no overshoot when the contact closes late enough. Design rules are under *Precharge* above.
- [x] (b) Accidental hot-plug: bank only 81.5 / 86.3 V (matches the earlier 81.6 / 86.4 V). Board as drawn: 73.8 / 79.4 / 84.0 V at 0.5 / 1 / 2 µH lead, so the precharge rule is needed. The TVS here is modelled the right way round (S5).
- [x] (c) Damper: halves the lead/bank resonance peak at ≈ 16–19 kHz, and cuts V+ ripple by ≈ 30 %. ❌ R61 overheats; see the PCB item above.
- [x] (d) Regen with the battery disconnected: ✅ with the VBUS_FAST trip at 53 V, braking at 10–62 A peaks at 53.5–56 V (≈ 4–5.5 µs from 53 V to bridge off, mostly the C89 filter). Without the trip, V+ passes 76 V in 44–94 µs at 30–62 A, so the hardware trip (N36/N43) is mandatory. False trips: at full battery, 62 A at 15 kHz leaves only 0.7 V margin to 53 V (20 kHz: 1.7 V). Use 20 kHz PWM, or set the trip at 54 V.
- [x] (e) Load steps: ✅ with a realistic ≈ 100 µs current ramp, V+ stays above U7's turn-off at 36 V and below the trip at 50.4 V. Instant (1 µs) steps are worse: 62 A drawn from a cold, empty battery dips to ≈ 26 V (U7 off ≈ 26.9 V, *assumed* from the MAX1776x EN threshold, check the MAX17760 datasheet), and dropping 30 A at full battery reaches 53.8 V (false OV trip). Firmware: limit the current slew rate, and reduce the current limit at low battery.
- [x] (f) Sensing at the extremes: ✅ VBUS/phase dividers cover 0–73.4 V (17.9 mV/step); at 90 V the pin clamp takes only ≈ 21 µA. Gain 40 saturates at exactly ±70 A (8 A headroom over the 62 A peak). NTC inputs are fine from −40 to 150 °C; the motor channel reads 120 °C as 81 °C unless R39 is subtracted (N7, mandatory).

**Before ordering**
- [ ] **Add LCSC numbers on BOTH boards** (main board and `hardware/encoder_board/`): most parts have only an MPN. JLCPCB assembly needs the LCSC C-number for every part. Recheck stock for C24–C26 and L2.

**Firmware and bring-up**
- [x] **Firmware step 1 (20 Dec): project base.** CubeMX CMake project from `firmware/nexus_drive.ioc` (SYSCLK 160 MHz, FDCAN 80 MHz, team CAN timing from U5), status LED in the main loop. Builds with the CubeIDE 2.2 toolchain: 25.8 kB flash, 2.8 kB RAM.
- [ ] **Firmware plan (23 Dec): steps 2-9 are in [docs/firmware-plan.md](docs/firmware-plan.md)** - 2 CAN-FD transport (U4 TDC, one timing table), 3 protocol layer + host tool (**blocked on U8**), 4 BM78 on USART3 and the DRV8353 on SPI4, 5 encoders (MA702 on SPI1, ports on SPI2/SPI3), 6 sensing, 7 TIM1 PWM and break (N43), 8 faults and state machine, 9 FOC. Order of work: step 2 first (NUCLEO loopback, needs nobody), then step 7, then the rest as parts and boards arrive.
- [x] **Firmware step 2 (23 Dec): CAN-FD transport.** `firmware/Core/Src/nexus_can.c` - team bit timing in one table (1 Mbit/s nominal, 2.5 Mbit/s data, 87.5 % both phases, and a ready 5 Mbit/s row for U7), transmitter delay compensation (U4), one hardware range filter into RX FIFO 0, receive interrupt into a 16-frame queue, an 8-frame transmit queue, error counters, and bus-off recovery after 200 ms. The transceiver's STB pin is owned by this module, so nothing can reach the bus until the firmware says so. A CMake option picks the mode (`-DNEXUS_CAN_MODE=NORMAL|LOOPBACK_INT|LOOPBACK_EXT`); the NUCLEO preset defaults to internal loopback, which needs no transceiver and cannot disturb a live bus. A loopback build also runs a self-test (classic 8-byte and FD/BRS 64-byte frames echoed back) and then sends a 24-byte FD probe frame every 200 ms, with the result on the status LED (on a NUCLEO: LD2 at 5 Hz = failure). Drive build: 31.0 kB flash, 4.6 kB RAM. **Not yet run on hardware.**
- [x] **Firmware step 7 (25 Dec): TIM1 PWM and the break path.** `firmware/Core/Src/nexus_pwm.c` - centre-aligned complementary PWM at **20 kHz** (N10), **500 ns dead time** as a safe starting value (DTG = 80; the DRV8353's own dead time adds to it, so both need measuring), and the break set up as N43 requires: a low on `DRV_nFAULT` turns the high sides off and the low sides on, the master output enable is cleared in hardware, and the fault **latches** until the firmware clears it and the fault line is high again. The module owns `GATE_EN` as well, so a break brakes the motor (gate driver still on) while `NexusPwm_Disable()` lets it coast (gate driver off). The fault pin is also polled as a backstop. A CMake option `-DNEXUS_PWM_DEMO=ON` adds a scope sequence (2 s off, 5 s at 25/50/75 % duty, 5 s of a 2 Hz three-phase sine, then a software break that is checked and cleared); it is on by default only for the NUCLEO, **because it enables the gate driver**. Drive build: 34.2 kB flash, 4.7 kB RAM. **Not yet run on hardware.**
- [x] **Firmware step 8 (25 Dec): state machine, faults and safety limits.** `firmware/Core/Src/nexus_fault.c` - one supervisor that owns the drive state (idle, calibrating, ready, running, fault), a latching fault registry of 10 numbered faults, and the limits from the December sims in one place (OV 54 V as the slow second line behind the 53 V comparator, UV 30 V, 62 A limit derated to 50 % between 40 V and 36 V, the 100 us current ramp, FET 110 C / motor 100 C as starting values, 50 ms CAN command timeout). Each fault says whether the drive **brakes or coasts**, with the reason written next to it - those choices need the lead's agreement before the drive carries weight. The status LED now blinks the fault number (1 = gate driver ... 10 = internal), so a bench test needs no debugger, and `Error_Handler()` makes the power stage safe and blinks 10 instead of sitting dark. Measurements come in through `NexusFault_Update*()` calls that steps 5 and 6 will feed. Drive build: 35.3 kB flash, 4.7 kB RAM. **Not yet run on hardware.**
- [ ] **Step 8 decisions for the lead and the team:** the **brake-or-coast table** per fault (braking on overvoltage, encoder loss and CAN timeout; coasting on undervoltage, overcurrent and over-temperature); the **temperature limits** (110 C FET, 100 C motor) against the FET and motor datasheets; and whether a CAN timeout should brake or hold the last position once the control loop exists.
- [ ] **FW2: the VBUS_FAST comparator is not configured yet.** Sims D/E make the ~53 V hardware trip mandatory before the first motor spin (N36/N43), but `VBUS_FAST` (PA1) is only a `GPIO_Analog` pin in `nexus_drive.ioc`: no comparator, no DAC reference, no route to TIM1's second break input. That needs an `.ioc` change and a CubeMX regeneration, so it is its own step. The firmware overvoltage check in step 8 is the slower backstop, not a substitute.
- [ ] **Step 2, 7 and 8 decisions to revisit:** retransmission is **off** (a retried frame on a 1 kHz control bus is already stale); a full receive queue drops the **newest** frame, which step 3 may reverse once frames have meaning; the FDCAN and TIM1-break interrupt handlers live in `nexus_can.c` and `nexus_pwm.c` because those NVIC boxes are not ticked in `nexus_drive.ioc` - if they ever are, delete those handlers or the link will fail; **TIM1 lock level is off** and should become level 1 (freezing dead time, break and idle levels until reset) once the dead time has been measured; the repetition counter is 0 and step 6 sets it when it picks the ADC trigger edge; **running is still allowed straight from idle**, which step 6 must refuse once the current-sense offsets need calibrating first.
- [ ] **Firmware decisions waiting on other people:** **U8** - which CAN protocol the drive speaks (recommendation in the plan: start with ODrive CANSimple behind a swappable protocol layer); **the external encoder type** for the two J5 ports (team); **node-ID storage in flash**, to be designed with step 3.
- [ ] **FW1: the NUCLEO-G474RE is not the drive's chip package.** It has a 24 MHz crystal (drive: 16 MHz), handled by the `Nucleo` preset. Its 64-pin STM32G474RE has no port E and no PD8–PD10, so on the NUCLEO there is **no SPI4 to the DRV8353** (PE12–14, nCS PD10), **no USART3_RX** (PE15), and no ADC inputs on PE8/PE9/PE11/PD8. Steps 3 and 4 need a NUCLEO remap (for example USART3_RX on PB11, the DRV8353 on SPI1/SPI3 pins), or wait for a drive board.
- [ ] **N43:** TIM1 break = all low sides on needs OISxN = 1, OISx = 0 and OSSI set. *Set in firmware 25 Dec (step 7, `nexus_pwm.c`), with the break latching (no automatic output enable) and a software-break self-test.* **Still to do: the bench test** with the motor shorted at low voltage, and a check that pulling PB12 low really trips the break - the BKINP/BKP polarity pair is easy to get backwards, so the firmware also polls the pin as a backstop.
- [x] **N10:** start PWM at 15–20 kHz (decided 10 Dec). Sims D2 and C2 favour **20 kHz**: more margin against false OV trips at full battery, and less R61 heating than 15 kHz. *Firmware set to 20 kHz on 25 Dec (step 7): centre-aligned, reload 4000 counts from the 160 MHz timer clock.*
- [ ] **From sims D/E:** configure the VBUS_FAST hardware trip (≈ 53–54 V) before the first motor spin; limit the current slew rate (≈ 100 µs ramps); reduce the current limit at low battery.
- [ ] **N29:** measure the +3.3 V current with both external encoders connected (U9 is a 300 mA part).
- [ ] **N38:** MA702 for the prototype; consider MA730 (same footprint) at bring-up if low-speed smoothness needs it.
- [ ] **P8:** test the BM78 range with the housing closed.

**Docs**
- [ ] **N19:** commit the literature review (moteus, ODrive, ODESC, ODRI, Tinymovr, VESC, GIM6010) to `docs/`.

## Lead review (21 Dec 2026)

Reviewed at commit `0963956`: everything since the 9 Dec schematic review. **The schematic is signed off. The board is not ready to order:** the logic side is routed, and the power side is half done (251 unconnected, by the team's own DRC). The list below is the gate for ordering. Nothing on it is a design change; it is finishing work plus a few checks.

### What was done since 9 Dec (accepted)

| Date | Work | Verdict |
| --- | --- | --- |
| 10 Dec | N44 (C91 on VM), N45 (R50/C80/C81 to GNDPWR), N47 (VREF on +3VA), N49 (spec table) | Accepted |
| 10 Dec | N46: no tall capacitors, moteus approach: RC damper plus the PDB precharge rule | Accepted. The power-up rule in this README is now a robot operating rule |
| 10–11 Dec | Ø22 mm shaft hole, power stage moved 3 mm, MA702 on a bridged encoder board | Accepted. The encoder board is fully routed with DRC 0 |
| 13 Dec | Simulations A–F | Good work. Results feed the precharge, PWM and firmware items below |
| 14 Dec | N50 (two GH CAN connectors, ODrive S1 pinout), N51 (SW1 slide switch), E1 (R61–R64, 4 × 0.39 Ω 1 W), E2 (damper kept at 8 caps) | Accepted. Values checked in the schematic |
| 17 Dec | In1/In2 plane split | Accepted |
| 18 Dec | Crystal YXC X322516MLB4SI with 12 pF load caps | Accepted: 2 × (9 − 3) pF = 12 pF, and the same part as the USB-CAN adapter |
| 18–20 Dec | Logic-side routing and the handoff file | Accepted. The handoff file is clear enough for someone else to finish the board |

### Must do before ordering

- [ ] **Finish the routing** (power owner), following [docs/pcb-routing-handoff.md](docs/pcb-routing-handoff.md). Order only at **0 unconnected and 0 violations** with `kicad-cli pcb drc --refill-zones --severity-all`.
- [ ] **RT3: place the 7 parked parts.** Checked in the PCB file: JP3, R12, R13, FB1, C11, C12 and NT1 still sit 70–80 mm outside the board. Also C18 and U5.25 (GND) are unconnected. DRC doesn't flag parked parts, so check this by eye before ordering. *21 Dec (power owner): the 7 parts are placed and connected. C18 / U5.25 are still open (see RT3 above).*
- [x] **P9:** *Done 21 Dec (power owner): the 7 vias at y +36 mm by X1/X3 and the dangling GNDPWR via at (−6.7, +11.1) deleted. `--severity-all` DRC: 0 hole-to-hole warnings.* Checked in the PCB file: a via at (11.3, 36.0) overlaps X3's pin-1 hole (−0.03 mm between drill edges), and four vias at X1 are 0.10–0.20 mm from its hole. Delete them.
- [ ] **RT1:** pick one of the three options in the handoff file. A DRC exclusion is fine, if it carries a comment saying why.
- [x] **RT2:** decide the VPH/TEMP/GNDA path before In2 is poured under the power stage. *Done 21 Dec (power owner): routed on In2; see RT2 above.*
- [ ] **N50: confirm the CAN pinout against a real S1** before ordering, as the item itself says.
- [ ] **P12, M1, M2: mech answers.** Back-side clearance, shaft height and magnet, hole size and heat-sink area. M1 blocks the encoder board order.
- [ ] **P10:** D6 height under the heat-sink gap pad.
- [ ] **LCSC numbers on both boards**, and the J10 footprint refresh, R64 position and silkscreen items from the open list.
- [x] **FL1: swap the CAN choke to the plain TDK ACT1210-510-2P-TL00** *(added 23 Dec; found by the USB-CAN adapter team)*. *Done 31 Dec in the schematic, PCB, footprint and parts notes; the pads and placement are unchanged. The original note follows.* The ACT1210**D**-510-2P-TL00 in `hardware/can_fd.kicad_sch` is TDK's automotive variant and is not listed at LCSC or JLCPCB. The ACT1210-510-2P-TL00 (LCSC `C95572`, JLC Extended) has the same 51 µH, pinout (windings 1–4, 2–3) and land pattern, with 0.7 Ω per line instead of 3.0 Ω and 200 mA instead of 115 mA. The adapter checked the land pattern against the datasheet (see Nexus_usb_can README, *Footprint checks*). So it's a value/MPN change. Rename the footprint to drop the "D", and update the BOM and `hardware/comms-mcu-review.md`. The placement doesn't change.

### Firmware: CAN timing must match the robot

*Done 20–23 Dec (comms/MCU owner): `firmware/nexus_drive.ioc` and `nexus_can.c` use this table, with the TDC offsets below. Not yet run on hardware. The original note follows.*

`firmware/STM32G474 Pinout.ioc` still has **1 Mbit/s at 80 % and 5 Mbit/s data at 75 %** (nominal 1 + 63 + 16 tq, data 1 + 11 + 4 tq at 80 MHz). Since 17 Dec the team standard is **87.5 % in both phases, and the robot's buses run 1 / 2.5 Mbit/s** (stm32_zeuss, and the USB-CAN adapter's ROBOT profile). A drive at other settings is silent on the robot's bus. Change it to:

| Phase | Rate | Prescaler | Seg1 | Seg2 | SJW | Sample point |
| --- | --- | --- | --- | --- | --- | --- |
| Nominal | 1 Mbit/s | 1 | 69 | 10 | 10 | 87.5 % |
| Data | 2.5 Mbit/s | 1 | 27 | 4 | 4 | 87.5 % |
| Data, later (FAST) | 5 Mbit/s | 1 | 13 | 2 | 2 | 87.5 % |

- These are the robot STM32's exact values, at the same 80 MHz CAN clock.
- Make the data rate a stored setting, not a CubeMX constant, so the drive can follow the bus to 5 Mbit/s later (the 7-drives-per-bus case in the USB-CAN review).
- Set the transmitter delay compensation at the data sample point: 28 tq at 2.5 Mbit/s, 14 tq at 5 Mbit/s. The robot firmware lost FD once to a wrong offset.

### Firmware: carried over, already on the open list

N43 (TIM1 break), N10 (20 kHz PWM), the VBUS_FAST trip at 53–54 V before the first spin, current slew limits, and N29 (3.3 V current with both encoders) all stay as written.

## Shaft through-hole rework (9–10 Dec 2026)

The motor shaft (Ø20 mm) now passes through the board, and the rotor encoder sits on a small board that bridges the shaft end.

- **Main board:**
  - Ø22 mm hole on the motor axis. The outline, flat and H1–H4 are unchanged.
  - The power stage moved 3 mm away from the axis, with its copper, vias and DC-link zones. X1/X3 moved 0.5 mm inward and 1 mm up to stay clear of the edge.
  - The DRV8353 (U5) and its parts moved from the axis to the right of the hole, next to the leg C FETs. NT8 is under it. The In1 GND/GNDPWR split is redrawn so U5 sits on a GND island with the GNDPWR bridge area just below it.
  - Five DC-link caps (C42–C46) no longer fit under the bridge. They are now right of it on the back, with C74, in two rows on extended V+ and GNDPWR pours. J7 (brake resistor, V+) is on the same pour.
  - Parts that were inside the hole were re-placed nearby: MCU analog caps, the FET and motor temperature parts, the test points, the encoder SPI resistors, C78 and C82. Making room for H5 moved R17/R18 and R51/R52 a little.
  - The heat-sink contact area moved with the power stage: it is now x ±17.6, y −30.2 to −11.4 mm from the motor axis.
  - DRC: 0 errors. Parity: clean apart from the 4 board-only holes. 341 connections are unrouted (10 Dec); the fanout around the old centre was removed.
- **Encoder:**
  - U6 is gone from the main schematic. J9 (2 × 3 header, 2.54 mm) carries +3V, SCLK, MISO, MOSI, CS and GND, through the same 22 Ω series resistors as before.
  - `hardware/encoder_board/` holds U1 (MA702GQ, bottom side, on the axis), C1/C2, J1 and the standoff hole H1. It is 38 × 13 mm, routed on 2 layers with GND pours. ERC 0 errors, DRC 0 errors, parity clean.
  - **Bridged mounting:** the board spans the shaft end. The J1/J9 stacking header is at one end and an M2 standoff (main-board H5, board-only NPTH) at the other. The standoff sets the height and the magnet air gap; the header only carries signals. The board coordinates match the main board, so J1 sits exactly over J9 and H1 over H5.
- **Still open:**
  - [ ] **S1:** How far the shaft sticks out above the board, and the magnet. These set the M2 standoff length and the stacking-header height (the two must match), and so the air gap. The shaft model's pocket is Ø6.1 × 1.5 mm, but the planned magnet is Ø8 × 3 mm: confirm which with mech.
  - [ ] **S2:** Hole clearance (Ø22 mm assumed) and the new heat-sink contact area. Confirm both with mech.
  - [ ] **S3:** Gate traces now run up to about 35 mm, from U5 to leg A. Route them as tight gate/return pairs, with the GH/GL and SH/SL Kelvin pairs on an inner layer around the bottom of the hole.
  - [ ] **S4:** C78 (+5 V) and C82 (+3.3 V) output caps are now 8–11 mm from U8/U9. Move them back when the left side is routed, or add a small cap at each buck output.
  - [ ] **S5:** `sim/run_sims.py` has the TVS diode reversed: anode on V+, so it conducts all the time. Fix it before simulation item (b).

## Requests from the lead (12 Dec 2026)

These come from the project lead after the 12 Dec review. Item numbers continue from N49 and P11.

- [x] **N50: CAN on two connectors, like ODrive S1.** *Done 14 Dec (schematic): J3 = CAN IN, J10 = CAN OUT, both SM04B-GHS-TB, wired 1:1. Pinout 1 = 12 V pass-through (not used on our board), 2 = CANH, 3 = CANL, 4 = CAN_GND pass-through. CAN_GND is not tied to board GND, as on the S1; R65 (0 Ω, DNP) can tie it if bench tests need it. Then tie the bus ground to DC− at one point in the system (ODrive's rule). The pin order is from ODrive's USB-CAN datasheet (CANH/CANL on pins 2/3), the S1 datasheet notes (12 V in optional, GND NC) and a third-party copy of the S1 table: **confirm against a real S1 or the S1 pinout figure before ordering.***
  - **Now:** J3 is one JST PH 6-pin (2.0 mm) carrying CAN in and out. Pins 1–3 and 4–6 are the same CANH, CANL and GND, so both cables crimp into one housing.
  - **Wanted:** **two JST GH 4-pin connectors (SM04B-GHS-TB), one for CAN in and one for CAN out**, the same as the two CAN headers on the ODrive S1. Wire them 1:1 on the board with the same pinout, so every cable in the chain is identical. GH also has a locking latch, which suits a vibrating robot.
  - Use the ODrive S1 CAN pinout (from the drawing in the S1 datasheet), so the existing ODrive CAN harness can be reused when the drivers replace the S1s.
  - ODrive's documentation describes the S1's CAN GND pin as not connected inside the drive. Ours ties it to board GND. Check the S1 datasheet, decide which you want, and note why.
- [x] **N51: CAN termination on a switch, not a solder jumper.** *Done 14 Dec (schematic): JP2 → SW1 "CAN 120R", 1-position low-profile SMD slide DIP (footprint SW_DIP_SPSTx01_Slide_6.7x4.1mm LowProfile); pick the exact MPN at the LCSC step. Place it at the edge next to J3/J10. Access with the housing on is still a mech question (P12).*
  - **Now:** R3 (120 Ω) is switched by JP2, a solder jumper that is open by default, on the back next to J3. The two drivers at the ends of the bus need it bridged with solder.
  - **Wanted:** a small SMD DIP or slide switch in place of JP2, in series with R3, like the "CAN 120R" DIP switch in ODrive's CAN guide.
  - Put it where it can be reached with the driver mounted in the actuator, for example at the edge next to the CAN connectors. Confirm access with mech.
- [x] **Crystal load caps (18 Dec, from the USB-CAN adapter review, item U2 in [docs/usb-adapter-notes.md](docs/usb-adapter-notes.md)).** Y1 was a 9 pF-load crystal (Abracon ABM8-16.000MHZ-9-D1G-T) with 10 pF load caps. That gives about 8 pF, so the clock runs slightly fast. Now: Y1 = **YXC X322516MLB4SI** (16 MHz, 3225, CL 9 pF, JLC basic C13738, the same part as the adapter). **C1/C3 = 12 pF** (CL10C120JB8NNNC), from C ≈ 2 × (CL − 3 pF stray). Same footprints; schematic and PCB fields updated, nets unchanged. The Abracon part is a drop-in alternative.
- [ ] **P12: back-side parts, check with mech before routing further.**
  - **142 of the 236 parts are on the back**, up to about 2.5 mm tall. The tallest are the 1210/1812 capacitors (C24–C26, C78, C81, C82, C91–C99), D10 and FL1. The rest include U1 (MCU), C39–C74 under the FETs, U8/U9 with L1/L3, U2, R61 and the test points.
  - **Ask mech:**
    - Which side faces the motor? How much clearance is there under the board between the bosses, including near the shaft and anything that rotates?
    - Can the board be fitted and removed without back-side parts touching the housing, the bosses or the phase leads?
    - After assembly, can J2 (SWD), the test points and the termination switch (N51) still be reached?
  - **If clearance is short:** move the tallest parts to the front, use lower-profile packages, or raise the bosses.

## PCB review (12 Dec 2026)

This review covers `main` at `35f48bb`: the 6–11 Dec work (P2 decoupling, TVS at the XT60, ground planes and power copper, the N46 damper, the shaft through-hole and the stacked encoder board). It was checked with ERC, DRC with schematic parity (`--severity-all`), 3D renders of both sides and the part positions in `nexus_drive.kicad_pcb`. Coordinates are in mm from the motor axis (215, 100), with +Y downward as in KiCad.

**Checks:**
- **ERC:** 0 errors.
- **DRC:** 0 errors. Parity is clean apart from the 4 board-only holes. 341 connections are unrouted.
- **Encoder board:** DRC 0 errors and fully routed. The only warnings are silkscreen.

**Verdict:** good progress, and the rework around the shaft hole is clean. One cleanup (P9) must be done before ordering. The rest is checks.

### ✅ Good
- **P2 is closed:** C19 and C18 are now 0.9–1.1 mm from their pins, C20 1.3 mm and C23 2.6 mm.
- **D10 at the XT60:** the clamp loop dropped from 11–16 mm to about 4–5 mm.
- **In1 ground planes:** GND, plus GNDPWR under the power stage, with a single link at NT8. About 125 pads are fanned out.
- **P1 is closed:** the connectors stay on the left edge, and mech builds the housing exit around them.
- **Heat-sink contact area:** it moved with the power stage. Q1–Q6 sit at y +16 / +25.5, clear of the Ø22 mm hole.
- **Shaft and encoder:** the bridged encoder board puts the MA702 on the axis, with the standoff setting the air gap. The team has already flagged S1–S5.

### 🟠 Fix before ordering
- [x] **P9: leftover vias at the phase pads.** *Done 21 Dec.* When X1 and X3 moved for the shaft hole, 7 stitching vias at y ≈ +36 stayed behind. They now overlap the phase pads' own PTH holes: **0.0 mm hole-to-hole at X3**, and 0.10–0.20 mm at X1. A fab will reject or mis-drill these. KiCad lists them as warnings (local override), so "DRC 0 errors" did not show them. Delete them. They are also unconnected on one layer, so the phase pads' own vias already do the job.

  At the same time, delete the other dangling copper: 5 one-layer vias, (−10.9, −6.5), (−18.0, −5.2), (−17.1, −5.3), (+4.1, −12.2) on GND and (−6.7, +11.1) on GNDPWR, plus a 0.8 mm GNDPWR track stub at (+24.8, +7.4). Run DRC with `--severity-all` before ordering.

### 🟡 Check
- [ ] **P10: D6 is inside the heat-sink contact area.** It moved between Q4 and Q6, at (+6.3, +25.6). SOD-523 is about 0.6–0.8 mm tall, close to the FET height. Confirm it sits below the FET tops with the gap pad compressed, or cut the gap pad around it.
- [ ] **P11: damper sizing in simulation (b)/(c).** The damper capacitor (8 × 10 µF) is about half the DC-link bank (36 × 4.7 µF). A parallel RC damper works best when its capacitor is at least as large as the bank's. Use the real capacitance at 50 V from the Murata DC-bias curves, which is often well under half of nominal for 100 V X7R. If the hot-plug peak is still high, add damper capacitors before routing that corner. *Answered 13 Dec by sim C3: more capacitors lower the hot-plug peak but make R61 hotter; see E2 in [Open questions for other teams](#open-questions-for-other-teams-13-dec-2026).*

## Latest schematic review (9 Dec 2026)

This review covers the schematic on `main` at `c1c93da`. The schematic has not changed since `5ddcc87` (3 Dec). It was checked against the board-file netlist (every pin of U1, U2, U5–U12 and their passives), TI's DRV8353 pin table and Table 21, the mjbots moteus documentation, and a re-run of the team's hot-plug model. Item numbers continue from N43.

**Verdict:** the schematic is correct, and it is a moteus-class design: the same core parts as the moteus x1, plus a hardware overvoltage trip, a brake-chopper option and Bluetooth. All 9 Dec items are closed (below).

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

### Closed (9–10 Dec)
- **N44:** C91 22 µF added on VM next to C19 (TI Table 21).
- **N45:** R50, C80 (and U7's output cap C81) moved to GNDPWR.
- **N46:** flat parts only, moteus approach. See below.
- **N47:** VREF and C18 on +3VA.
- **N48:** optional gate footprints not needed (IDRIVE sets the edges).
- **N49:** spec table corrected.
- **N10:** PWM 15–20 kHz for bring-up.
- **N41:** moot (C83/C84 removed).

### N46 decision (10 Dec 2026): flat parts only, moteus x1 approach

The lead wants no tall capacitors, so C83/C84 are **removed**. The bus is now the same as moteus x1: the 36 × 4.7 µF ceramic bank, plus an **RC damper** on the `Power Input` sheet (A3 now, block on the right half): R61 0.1 Ω 2512 (RL2512FK-070R1L, LCSC C326592) in series with C92–C99, 8 × 10 µF 100 V X7S 1210 (GRM32EC72A106KE05L, LCSC C576517), from V+ to GNDPWR. The damper settles the battery-lead / ceramic-bank resonance (≈ 1 µH with ≈ 100 µF gives ≈ 15–20 kHz, right at the PWM frequency). Every part is ≤ 2.5 mm tall.

**System rule:** always power up through the PDB precharge, never hot-plug. See [Power-up rule](#power-up-rule-always-precharge-never-hot-plug).

**Why not an on-board inrush limiter (tried 10 Dec, dropped):** a hot-swap controller (LM5069) needs a FET that survives being half-on while the bus charges. The flat FET built for that (Nexperia PSMN2R3-100SSE) is out of stock everywhere (DigiKey: Dec 2027). The stocked flat alternative, BSC027N10NS5, fails its datasheet SOA by about 3× (≈ 1.8 A at 50 V for 1 ms, against ≈ 5 A needed). Normal switching FETs suffer thermal runaway when half-on. A suitable FET exists only in D2PAK (TI CSD19536KTT, ≈ 4.5 mm tall). We checked the 7-driver comparison: no driver uses an on-board hot-swap. Ceramic-only boards rely on voltage margin (60 V FETs at ≈ 24 V: ODRI, Tinymovr, VESC) or on an external precharge (moteus at 48 V). Boards with bulk use electrolytic or tantalum (ODrive, GIM6010). At 50.4 V on 80 V FETs, only the moteus approach fits without tall parts. If the team later wants automatic hot-plug protection, the options are the D2PAK FET + LM5069, or bringing C83/C84 back in a housing pocket.

Remaining work is in [Open items](#open-items-10-dec-2026).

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
- [ ] **P6: input to bridges.** *10 Dec: C83/C84 are gone (N46).* Give the J4 → bridge path wide copper on both outer layers, plus via strips into the inner planes.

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

### Placement rules
- **Shaft hole and encoder:** Ø22 mm hole on the motor axis for the Ø20 mm shaft; nothing within 11.8 mm of the axis. The MA702 is on `hardware/encoder_board/`, which bridges the shaft end: J9 (signals) at axis + (−16.4, −1.0) mm and the M2 standoff H5 at axis + (15.0, −3.7) mm.
- **Connectors:** J3 (CAN) and J5 (sensors) at the edge facing the cable exit; J4 (XT60) where the battery lead can reach; J2 (SWD, vertical plug) where a probe cable fits with the cover off.
- **U10 (BM78):** antenna at the board edge, no copper on any layer under it, metal kept at least 15 mm away. Check the range with the actuator housing and cover fitted.
- **Power stage:** half-bridges, shunts and phase pads close to the motor phase leads; DC-link capacitors spread along the bridges, with the RC damper (R61, C92–C99) next to the bank; XT60 and TVS D10 on a short, wide path to the bridges.
- **Grounds:** U7 now returns entirely to GNDPWR (N45), so its switching current no longer crosses the GND–GNDPWR tie NT8 (N26). Keep the GNDA star point quiet, away from switching currents.

### Steps
1. ✅ Replace the board outline and holes with the new outline and set the 4-layer 1.6 mm stack-up.
2. ✅ Update the PCB from the schematic: about 90 new parts, new footprints for J2, J3, FL1 and Y1, and J1 removed. Old routing deleted; all parts parked off the board.
3. ✅ Place the fixed parts first (U6, mounting holes, connectors, BM78), then the power stage and DC-link bank, regulators, gate driver and MCU, then the rest. **2 Dec: first full placement done**, all 228 parts on the board. **3 Dec: reviewed and tuned**, with no DRC errors and parity clean (only the 4 board-only holes, silkscreen and unrouted nets are reported).
   - **Front:** power stage in 3 columns between the lower screws, phase pads at the bottom; XT60, J3 and J5 on the left cable edge; BM78 at the top, with its antenna at the edge; DRV8353 above the bridges; 12 V buck on the right; brake provision (DNP) right of the bridges; status LEDs around H1, clear of the SWD plug (J2).
   - **Back:** U6 on the axis, MCU above it, DC-link ceramics and snubbers under the FETs, +5 V/+3.3 V bucks on the left.
   - **Kelvin net ties** sit under each shunt body, so the sense traces leave from the inner pad edges.
   - 3 Dec tuning details are in [docs/review-history.md](docs/review-history.md).
4. Route power and ground planes first, then the gate drive and current sense, then the signals.
   - **Layout split (3 Dec):** only one person edits `nexus_drive.kicad_pcb` at a time, because it can't be merged.
     - **Power owner:** FETs, shunts and Kelvin ties, the DC-link caps (C39–C74), the damper R61/C92–C99, C24–C26, gate resistors and diodes, the DRV8353 and its caps, U7 12 V buck, brake chopper, XT60.
     - **Comms/MCU owner:** MCU, CAN, encoders/J9, BM78, U8/U9 bucks, sensing, LEDs. *Confirmed 12 Dec: the comms/MCU owner routes this area (the power owner did the shaft-hole rework).*
   - **Fixed for everyone:**
     - the Ø90 outline and H1–H4;
     - the front heat-sink contact area (x ±17.6, y −30.2 to −11.4 mm from the motor axis since the shaft rework), which holds only the FETs, NTCs and Kelvin ties;
     - the phase pads at the bottom edge, and all cables on the left edge;
     - the Ø22 mm shaft hole, J9 and H5 (encoder board);
     - the antenna keep-out.
   - **10 Dec:** *Update PCB from Schematic* done; C91 and the damper placed (see Open items).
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
- [x] Choose the main parts (gate driver ✅, MOSFETs ✅, MCU ✅, shunts ✅, encoder ✅)
- [x] Draw the schematic, reviewed 9 Dec (phase power section ✅, gate driver ✅, MCU pin connections ✅, CAN-FD ✅, encoders ✅, sensing ✅, logic supplies ✅, DC-link ✅, input protection ✅)
- [ ] Lay out the PCB
- [ ] Run design review, DRC and ERC
- [ ] Order and assemble the first prototype
- [ ] Bring up the board and write the firmware (FOC loop, communication)
- [ ] Test on a humanoid joint actuator

## Contributing

This project is under active development. Issues and pull requests are welcome. Please describe the change you're proposing, and why, before sending large design changes.

## License

No license has been chosen yet. Until one is added, all rights are reserved by the authors.
