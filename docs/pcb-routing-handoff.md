# PCB routing handoff (20 Dec 2026)

**For:** the power owner and the AI assistant routing the rest of `hardware/nexus_drive.kicad_pcb`.
**From:** the comms/MCU owner, who routed the logic side up to here and now moves to firmware.

The first part says what is finished and what must stay where it is. The second part is a suggested plan for what is left, with the traps found so far. The plan is advice: change it if you find something better, but keep the *fixed* items, or re-check what depends on them.

## 1. Conventions

- **Coordinates** in this file are in mm from the motor axis, which sits at KiCad (215, 100). +x is right (towards the flat gearbox edge), +y is down, as in KiCad. To get KiCad absolute coordinates, add 215 to x and 100 to y.
- **Sides:** U1 (STM32G474, LQFP-80) is on **B** at (0, −20.5), rot 180. U5 (DRV8353) is on **F** at (18, 4.75). U10 (BM78) is on **F** at (0, −32.5).
- **Layers:**
  - F and B carry signals and parts.
  - **In1** is the reference plane: GND (y < −10.5), GNDPWR (y > −10.5), and a **+3V island** (prio 2) at x −25.5…24, y −31.5…−12.5 under the MCU.
  - **In2** has a GND plane for logic only (y < 9.5) and carries the long logic buses. Below y 9.5, In2 has no pour. There it sits between In1 GNDPWR and the B DC-link pours, so it is shielded.
- **Rules:**
  - Board minimum is 0.2 mm track and 0.2 mm gap; vias are 0.6/0.3.
  - Custom rule **"HV copper spacing"** (`nexus_drive.kicad_dru`): tracks, vias and pours of the **Power** and **Gate** net classes keep **0.3 mm** from everything else. Pads are exempt from this rule.
  - The GNDPWR stitching vias near U5 are 0.8 mm.
- **DRC:** run `kicad-cli pcb drc --refill-zones …`. Without the refill, stale pour fills report about 200 false clearance errors.
- **Shaft hole:** r 11 mm at the origin. Keep track centres at r ≥ 11.6.

## 2. State now

DRC with zone refill: **1 violation** (item RT1 below), **251 unconnected**.

### Routed and verified (keep)

1. **MCU decoupling, crystal (Y1, C1/C3), U8/U9 encoder buffers, rails.** On F, 3 lanes run over the shaft hole:
   - +12V on the inside (y −11.75)
   - +5V in the middle (y −12.4, then east at y −10.6 to x 37 and down the right edge)

   Because of this rails band, **no vias are possible in the strip just under U1's bottom pin row** (y ≈ −13…−11.6).
2. **+3V:** no F rail any more. The In1 +3V island feeds everything through vias. The buck output (C82) uses island vias at (−14.45, −12.95) and (−15.45, −12.95).
3. **CAN** (stage 4): FL1, D1, and the pass-through on In2.
4. **MCU right column:**
   - Sense cap row on B at y −17.6: C29 (CURR_A), C28 (CURR_B), C37 (VPH_C), C36 (VPH_B), C33 (VPH_A).
   - B lanes from pins 8–12 to those caps.
   - OSC_IN/OSC_OUT, VBUS_FAST, and NRST (wall via (5, −22.25)).
5. **U5 fan-out (stage 6a):**
   - PWM vias at y −0.5/0.3, x 17.25…21.45 (CL, CH, BL, BH, AL, AH, GATE_EN).
   - SPI vias at x 23, y 1.3…4.5 (nCS, SCLK, SDI, SDO, nFAULT).
   - VGLS, DVDD and pin-39 tracks.
6. **MCU ↔ U5 bus on In2.** This is the long bus of 10 lines:

   | Section | What it is | Where |
   |---|---|---|
   | Start | Row vias inside U1's pin ring | y −15.4 / −16.05 |
   | Strip | Under the pin row | y −11.95…−14.75 |
   | Rise | North-east, east of U1 | x ≈ 4.7…8 |
   | East run | Eastward | y −14.1…−16.9 |
   | Descent | Down to the corridor top, under J2 | from x 14.5 |
   | Corridor | South along U7/L2 | x 22.7…26.8 |

   - The SPI lanes (nF, nCS, SCLK, SDI, SDO) end on the U5 SPI vias.
   - **CURR_A / CURR_B** leave their B lanes at vias (17.45, −18.35) and (19.5, −19.3), then run on In2 at y −18.35 / −18.75 and down x 26.35 / 26.8.
   - **Hop zone under U7/L2** (y −2.25…0.5): CURR_C and BRAKE_PWM cross over CURR_A/B on two short **B jumpers**, so the lanes reach U5 in its pin order.
     - CURR_C: vias (25.15, −1.55) → (28.0, −1.55).
     - BRAKE: vias (26.35, −2.25) → (28.65, −2.25).
     - B is free there between the 48 V resistors R62.1 and R62.2, with ≥ 0.6 mm kept from them.
   - **Corridor bottom, west to east:** +3VA 25.0, A 25.45, B 25.9, C 26.35, BRAKE 26.8. The lanes reach U5 east at y 5.3 / 5.8 / 8.95 / 9.35. The two 0.8 mm GNDPWR vias (24.81, 6.62) and (24.91, 8.12) leave no lane between them under the HV rule.
   - **At U5:**
     - R19 / R18 / R17 on F at x 22.7, y 6.15 / 7.19 / 8.23 (1.04 mm pitch, courtyard 1.03).
     - Output vias: A (24.0, 6.0), B (24.0, 7.35), C (21.6, 9.1). The C via is reached by an F trace under R17.
     - +3VA via (23, 5.3) goes to U5.24 (VREF).
   - **BRAKE_PWM** continues on In2 to vias (23.5, 18.6) for R60.1 and (18.7, 21.6) for U12.6. This closes **N42**.

### Fixed: do not move without re-checking the bus

- All vias and lanes listed in item 6 above.
- The rails band on F under U1, and the In1 +3V island.
- U1, U5 and U10 positions, and the sense cap row.

### Changes I made in the power area (please check)

- **Deleted a dead GNDPWR F stub**, (24.81, 6.62) → (24.81, 7.42). One end connected to nothing, and it blocked the only escape east of U5. Its via is kept.
- **19 Dec:**
  - C91 is horizontal at (17.7, 3.4).
  - C23 is at (13.25, 0.6) next to VGLS pin 40.
  - R45 is at (19.25, −2.05) beside U7.6.
  - The C77 GND via was removed; C77.2 → U7.2 is now on F.
  - U7's EP via moved into the EP at (22.0, −2.3).
  - +12V tail: diagonal to (11.9, −4.75), via (11.9, −1), then B to C91.1. This keeps it out of the H5 standoff keep-out (r 2.5 around (15, −3.7)).
- **U5 pin 39 → EP track:** now 0.2 mm wide and starts at the pad's inner tip (16.25, 2.24), so the DVDD/VGLS pins keep 0.3 mm.
- **In2 sense channel keep-outs deleted.** These were the 3.5 mm channel by NT8 and the TH1/TH2 leg from 17–18 Dec. BRAKE now goes the corridor way. VPH/TEMP/GNDA still need a route (see 3.5). Re-add a keep-out if you pour In2 below y 9.5.

## 3. What is left, with a suggested plan

### 3.1 Parts still parked outside the board (must be placed)

| Part | What it is | Suggested place |
|---|---|---|
| R12, R13 (2k) | Pull-ups for DRV_SDO / DRV_nFAULT to +3V | Near U1, where those lines leave the interior vias; +3V by island via |
| FB1, C11, C12 | +3V → +3VA ferrite filter | West (SW of U1, near C82 / L3 and the thermistor pull-ups R27/R31/R35). +3VA west branch from C13.1 in the B strip |
| NT1 (GNDA–GND tie) | The single GNDA ↔ GND point | On the GNDA tree, next to U1's VSSA (pin 27) |
| JP3 | BT_EAN jumper (to U10.20, TP6) | Near U10 / TP6 |

C18 (+3VA VREF bypass for U5) sits on B at (12.8, 3.0) and is not connected. It belongs near U5.24 / U5.25. There is no room on F east of U5, so look under U5's east side on B (y < 5, clear of R62.1 V+ by ≥ 0.6) or accept a short +3VA trace. **U5.25 (GND) is not connected yet** either.

### 3.2 PWM group, MCU → U5 (7 nets: CL, CH, BL, BH, AL, AH, GATE_EN)

The U5 end is done. My plan for the MCU side:

- **Lows and GE leave on F under U1** (U1 is on B, so F under it is free):
  - CL via1 at (2.75, −16.05); F lane south to a band at y −13.45.
  - AL stub (4.75, −14.55) → (4.75, −16.15) → via1 (5.1, −16.5).
  - BL via1 at about (−1.25, −17.85), straight up from pin 33.
  - GE via1 north-west of pin 22: stub north along x 4.25.
- **Highs (pins 56/57/58, top row):**
  - B paths east along y −23.25 / −23.75 / −24.25, then south.
  - Via1s: AH (−3.45, −19.05), BH (−2.75, −18.45), CH ≈ (−2.05, −17.3). CH must be ≥ 0.6 mm from the SCLK wrap corner (−1.99, −16.68).
- **F north route:**
  - CH, BL and BH pass between the BRAKE via (3.37, −15.4) and the AL via1.
  - AH and GE pass between the AL via1 and the wall GND via (5, −18.3).
- **Staircase F → In2** at y −13.45: CL 8.3, CH 9.2, BL 10.1, BH 11.0, AL 11.9, AH 12.8, GE 13.7. Then In2 lanes run east at y −8.4 … −10.8 (0.4 pitch) to the corridor x 18.2 … 20.6, and fan to the U5 PWM vias.

### 3.3 MCU escapes still open

- **Top-row pins** x −4.75…−2.05 must escape **outward**, because the high-side B paths block inward.
- **Left column:** CAN_TX/RX/STB, BOOT0, BT_* (RST_N, MODE, STATUS1/2, RX_IND, P2_4), LED_R/G/B, ENC1/2/3_CS, SPI1/2/3, P1_*/P2_* (encoder buffers).
- **Outward west in the B strip** under the bottom row: USART3 TX/RX (to U10.22/.23, TP7 (−13.5, −27), TP8 (−10.5, −24)), TEMP_FET_HS (pin 31), TEMP_MOTOR (pin 34), the +3VA west branch and the GND40 via. Lanes shift south as the hole recedes.
- **Small items:**
  - R53: R53.1 → U10.15 (P1_7); R53.2 → a GND via at about (−1.1, −20.25).
  - Pin 16 +3V via at about (8.6, −17.95).
  - C27 (F, (0.28, −14.3)) → the CURR_C row via (−0.62, −15.4) and the GND27 via (1.75, −15.4).
- **SWD:** J2 SWDIO/SWCLK/NRST. NRST already has its wall via at (5, −22.25).

### 3.4 Bluetooth (U10)

- **Antenna keep-out:** all layers, x −6…6, y −43.5…−36.3. Already drawn.
- U10's own library keep-out is F only.
- Nets: USART3, BT_*, LDO33_O decoupling, P1_7 (R53), BT_EAN (JP3).

### 3.5 Sense: VPH_A/B/C, TEMP_FET_HS/LS, TEMP_MOTOR, GNDA

- The VPH caps (C33/C36/C37) are done at the MCU end. The phase dividers by the power stage are not connected yet; the R24/R28/R32/R36 pad-2 nets are still open.
- **GNDA is its own net and needs a tree:** east cap row, VPH dividers, west TEMP caps (C32/C34/C35), R30/R34/R38, TH1/TH2, D7/J5. It ties to GND only at NT1.
- **Trap:** In2 is now taken by the bus:
  - The CURR_A/B lanes (y −18.35/−18.75, x 17.45…26.8).
  - The corridor x 22.7…26.8.
  - The hop zone (x 25…28.65, y −2.3…0.5).

  An In2 route for VPH going south on the east side must stay at x ≥ ≈ 30.6 past the hop zone, because GNDPWR via (29.78, −1.1) blocks it. Otherwise VPH needs a different path (e.g. west of the PWM corridor, past H5 at x ≈ 13.5).
- My earlier spots for VPH vias on their B drops: VPH_A (24.7, −20.6), VPH_B (23.2, −20.0), VPH_C (21.7, −19.4). They are clear of the A/B lanes.

### 3.6 Encoders, LEDs, CAN, the rest

J9 (encoder board) and J5 (external encoders), D8/D9/D12 LEDs, CAN_STB, TP links.

### 3.7 Power area (yours)

GNDPWR / V+ / +12V / U7 / brake chopper / gates / shunts / pours, as before. Remaining README items are P3–P7, P9–P11, R64 placement, J10 footprint refresh, silkscreen, and N26.

## 4. Problems found (open)

- **RT1, DRC (power area): C77.2 → U7.2 GNDPWR track vs the HV rule.**
  - This is the 19 Dec track by the comms owner.
  - A Power-class track entering a 0.5 mm pitch pin cannot keep 0.3 mm from **both** neighbours (U7.1 V+ and U7.3 VCC) while still touching the pin. The best I could get is 0.284 mm.
  - Options: a rule exception for pad entry, tie C77 to GNDPWR another way, or a DRC exclusion.
- **RT2: the In2 sense channel keep-outs were removed** (see section 2). Decide whether VPH/TEMP need a reserved In2 path before you pour In2 under the power stage.
- **RT3: the 7 parked parts** in 3.1 are not on the board. DRC does not flag them, but the board can't be ordered like this.
- **RT4: MCU pin swaps.** If you swap MCU pins to ease routing, update `firmware/nexus_drive.ioc` (then regenerate the code in CubeMX) and tell the comms/MCU owner: firmware is being written against the current pinout.
