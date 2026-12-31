# LCSC part list (31 Dec 2026)

LCSC numbers for JLCPCB assembly, for the main board and the encoder board. Stock is JLCPCB's own count on **31 Dec 2026**; check it again on the day of ordering. The numbers are **not in the schematics yet**.

## Problems to solve before ordering

| Part | Problem | Suggestion | Who decides |
| --- | --- | --- | --- |
| **U1** STM32G474MET6 (C730126) | **0 in stock.** The other LQFP-80 versions checked (G474MC, G474MB, G473ME, G473MC) have 0 or 1 | Buy elsewhere and send the chips to JLCPCB as consigned parts, or fit them by hand | Lead (buying) |
| **Q1–Q6** FDMT80080DC (C463720) | **18 in stock, enough for 3 boards** | Reserve them early, or buy elsewhere and consign | Power owner |
| **U10** BM78SPPS5MC2-0002AA (C1526209) | **5 in stock, enough for 5 boards** | Reserve early, or fit Bluetooth on some boards only | Comms owner, lead |
| **U7** MAX17760ATC+ (C1016532) | 28 in stock | Enough for a prototype run; reserve early | Power owner |
| **D10** SMBJ51D-M3/I (C1973904) | **0 in stock** | SMBJ51A, unidirectional: Diodes Inc. SMBJ51A-13-F (C135081, 24 in stock) or DOWO (C284023, 7,009). It clamps at 82.4 V, against 81.2 V for the SMBJ51D | Power owner |
| **TH1, TH2** CMFB103F3950FANT (C51597) | **Wrong size:** the part is 0805, the footprint is 0603 | Sunlord SDNT1608X103F3950FTF (C279936): 0603, 10 kΩ 1 %, B 3950, so the firmware formula stays the same | Comms owner |

## Replacements used in the list

- **Same part, other packing code:** C24–C26 and C39–C74.
- **Same value, voltage, dielectric and size, other maker or series:** C11, C17, C18, C21, C23, C87, C88, C90 (1 µF 25 V), C22, R49. The original C22 (`C0603X…`) is KEMET's flexible-termination series; the replacement has standard terminations.
- C39–C74 need 36 per board: 1,741 in stock is about 48 boards. The non-GRJ version `GRM31CC72A475KE11L` (C237304) has 325,056 in stock if that runs out.

## Main board

"Fit" is the number fitted per board.

| Ref | Fit | Value | MPN | LCSC | Stock | Note |
| --- | --- | --- | --- | --- | --- | --- |
| C1, C3 | 2 | 12pF | `CL10C120JB8NNNC` | C38523 | 502,357 |  |
| C2, C4–C9, C13, C15, C16, C30–C32, C34, C35, C86 | 16 | 100nF | `CL10B104KB8NNNC` | C1591 | 1,420,380 |  |
| C10, C12, C14 | 3 | 4.7uF | `CL21A475KAQNNNE` | C1779 | 2,182,339 |  |
| C11, C17, C18, C21, C23, C87, C88, C90 | 7 | 1uF / 1uF 25V | `CL10B105KA8NNNC` | C29936 | 3,232,484 | changed from `C1608X7R1E105K080AE`: listed part out of stock; 1 of 8 not fitted |
| C19, C76 | 2 | 0.1uF 100V | `GCJ188R72A104KA01D` | C161117 | 67,011 |  |
| C20, C77, C80 | 3 | 1uF | `GRM155R61E105KA12D` | C77009 | 862,312 |  |
| C22 | 1 | 47nF 100V | `C0603C473K1RAC7867` | C3881354 | 1,977 | changed from `C0603X473K1RAC7867`: listed part out of stock |
| C24–C26 | 3 | 0.1uF 100V | `C1812C104K1RAC7800` | C141243 | 1,248 | changed from `C1812C104K1RACTU`: same capacitor, other packing code |
| C27–C29 | 3 | 1000pF | `GRM155R71H102KA01D` | C77018 | 136,607 |  |
| C33, C36, C37 | 3 | 10nF | `CL10B103KB8NNNC` | C1589 | 929,629 |  |
| C38, C78, C81, C82, C91 | 5 | 22uF / 22uF 25V | `GRM32ER71E226KE15L` | C21397 | 110,572 |  |
| C39–C74 | 36 | 4.7uF 100V | `GRJ31CC72A475KE01L` | C3881858 | 1,741 | changed from `GRJ31CC72A475KE01K`: same capacitor, other packing code |
| C75 | 1 | 1uF 100V | `GCM21BC72A105KE36L` | C126585 | 49,302 |  |
| C79 | 1 | 5600pF | `GCM155R71E562KA37D` | C2941943 | 910 |  |
| C85 | 1 | 10uF | `CL21A106KAYNNNE` | C15850 | 8,905,241 |  |
| C89 | 1 | 1nF | `CL10B102KB8NNNC` | C1588 | 2,217,449 |  |
| C92–C99 | 8 | 10uF 100V X7S | `GRM32EC72A106KE05L` | C576517 | 127,421 |  |
| D1 | 1 | NUP2105L | `NUP2105LT1G` | C14486 | 187,425 |  |
| D4–D6 | 3 | BAT41KFILM | `BAT41KFILM` | C73150 | 43,644 |  |
| D7 | 1 | PESD5V0S1BA,115 | `PESD5V0S1BA,115` | C19224 | 229,096 |  |
| D8 | 1 | 150060VS75000 | `150060VS75000` | C6848499 | 34,178 |  |
| D9 | 1 | 150080M153000 | `150080M153000` | C6785001 | 658 |  |
| D10 | 1 | SMBJ51D-M3/I | `SMBJ51D-M3/I` | C1973904 | 0 | **no stock, see problems** |
| D11 | 1 | STPS1H100A | `STPS1H100A` | C165701 | 19,909 |  |
| D12 | 1 | 150060YS75000 | `150060YS75000` | C6784997 | 7,141 |  |
| D13 | 0 | STPS3H100U | `STPS3H100U` | C283521 | 481 | not fitted |
| F1, F2 | 2 | PTC 100mA hold | `MF-PSMF010X-2` | C116171 | 11,985 |  |
| FB1 | 1 | 600 Ohm @ 100MHz (0603) | `BLM18KG601SN1D` | C85833 | 1,258,028 |  |
| FL1 | 1 | ACT1210D-510-2P-TL00 | `ACT1210-510-2P-TL00` | C95572 | 18,425 | changed from `ACT1210D-510-2P-TL00`: lead decision, 23 Dec |
| J2 | 1 | FTSH-105-01-L-DV-K | `FTSH-105-01-L-DV-K` | C5155080 | 3,944 |  |
| J3, J10 | 2 | CAN IN / CAN OUT | `SM04B-GHS-TB(LF)(SN)` | C189895 | 94,925 |  |
| J4 | 1 | XT60PW-M | `XT60PW-M` | C98732 | 115,649 |  |
| J5 | 1 | SM14B-GHS-TB | `SM14B-GHS-TB(LF)(SN)` | C265343 | 853 |  |
| L1, L3 | 2 | 2.2uH | `DFE252012PD-2R2M=P2` | C237482 | 2,545 |  |
| L2 | 1 | 100uH | `SWPA6028S101MT` | C114214 | 3,387 |  |
| Q1–Q7 | 6 | FDMT80080DC | `FDMT80080DC` | C463720 | 18 | **low stock, see problems**; 1 of 7 not fitted |
| R1, R2, R27, R31, R35, R53, R59, R60 | 6 | 10k / 10k 1% | `RC0603FR-0710KL` | C98220 | 8,745,382 | 2 of 8 not fitted |
| R3 | 1 | 120R | `RC0603FR-07120RL` | C114640 | 1,572,220 |  |
| R4–R11, R20–R23 | 12 | 22R | `RC0603FR-0722RL` | C107701 | 665,707 |  |
| R12, R13 | 2 | 2k | `RC0402FR-072KL` | C60488 | 4,459,429 |  |
| R14–R16 | 3 | 0.5mOhm | `WSLF2512L5000FEA` | C844703 | 15,783 |  |
| R17–R19, R47 | 4 | 22 | `RC0402FR-0722RL` | C114765 | 6,056,557 |  |
| R24, R25, R28, R29, R32, R33, R36, R37, R55, R56 | 10 | 49.9k | `RC0805FR-0749K9L` | C114540 | 197,231 |  |
| R26, R30, R34, R38, R57 | 5 | 4.7k | `RC0603FR-074K7L` | C99782 | 7,539,924 |  |
| R39–R41 | 3 | 1k / 1k 1% | `RC0603FR-071KL` | C22548 | 8,452,091 |  |
| R42 | 1 | 1k5 | `RC0603FR-071K5L` | C114668 | 1,508,036 |  |
| R43 | 1 | 390R | `RC0603FR-07390RL` | C114620 | 814,218 |  |
| R44 | 1 | 42.2k 1% | `RC0402FR-0742K2L` | C276270 | 21,877 |  |
| R45 | 1 | 69.8k 1% | `RC0402FR-0769K8L` | C185402 | 174 |  |
| R46 | 1 | 80.6k 1% | `RC0402FR-0780K6L` | C155698 | 14,083 |  |
| R48 | 1 | 52.3k 1% | `RC0402FR-0752K3L` | C276275 | 9,517 |  |
| R49 | 1 | 226k 1% | `0402WGF2263TCE` | C26999 | 9,120 | changed from `RC0402FR-07226KL`: listed part out of stock |
| R50 | 1 | 16.2k 1% | `RC0402FR-0716K2L` | C138050 | 1,826 |  |
| R51 | 1 | 3.32M 1% | `RC0603FR-073M32L` | C327396 | 4,525 |  |
| R52 | 1 | 140k 1% | `RC0402FR-07140KL` | C114151 | 653,261 |  |
| R54 | 1 | 100R | `RC0603FR-07100RL` | C105588 | 4,835,748 |  |
| R58 | 0 | 10R | `RC0603FR-0710RL` | C109318 | 9,798,254 | not fitted |
| R61–R64 | 4 | 0.39 1W | `RL2512FK-070R39L` | C705614 | 5,752 |  |
| R65 | 0 | 0R DNP | `RC0603JR-070RL` | C95177 | 1,810,474 | not fitted |
| TH1, TH2 | 2 | 10k NTC | `SDNT1608X103F3950FTF` | C279936 | 207,656 | changed from `CMFB103F3950FANT`: listed part is 0805, pads are 0603 |
| U1 | 1 | STM32G474METx | `STM32G474MET6` | C730126 | 0 | **no stock, see problems** |
| U2 | 1 | TCAN1042GV | `TCAN1042GVDRQ1` | C2671658 | 332 |  |
| U3, U4 | 2 | USBLC6-4SC6 | `USBLC6-4SC6` | C111212 | 10,273 |  |
| U5 | 1 | DRV8353SRTAR | `DRV8353SRTAR` | C701785 | 4,798 |  |
| U7 | 1 | MAX17760ATC+ | `MAX17760ATC+` | C1016532 | 28 | **low stock, see problems** |
| U8 | 1 | TPS629206DRLR | `TPS629206DRLR` | C5219292 | 12,516 |  |
| U9 | 1 | TPS629203DRLR | `TPS629203DRLR` | C5219295 | 12,619 |  |
| U10 | 1 | BM78SPPS5MC2 | `BM78SPPS5MC2-0002AA` | C1526209 | 5 | **low stock, see problems** |
| U11 | 1 | TLV70036DDCR | `TLV70036DDCR` | C507267 | 741 |  |
| U12 | 0 | UCC27511A | `UCC27511ADBVR` | C2676982 | 1,752 | not fitted |
| Y1 | 1 | 16MHz | `X322516MLB4SI` | C13738 | 409,017 |  |
| SW1 | 1 | CAN 120R | `CHS-01TB` | C2680613 | 1,520 | new part, needs its new footprint |

**No LCSC number needed or possible yet:** J9 waits for the stacking height (M1). JP3 is a solder jumper. J7 and J8 are wire pads, not fitted.

## Encoder board

| Ref | Fit | Value | MPN | LCSC | Stock | Note |
| --- | --- | --- | --- | --- | --- | --- |
| U1 | 1 | MA702GQ-Z | `MA702GQ-Z` | C3824726 | 1,273 | |
| C1 | 1 | 100nF | `CL05B104KO5NNNC` | C1525 | 38,349,859 | 0402; no MPN in the schematic, suggested |
| C2 | 1 | 1uF | `CL10B105KA8NNNC` | C29936 | 3,232,484 | 0603; no MPN in the schematic, suggested |
| J1 | 1 | TO_MAIN_J9 | | | | waits for the stacking height (M1) |
