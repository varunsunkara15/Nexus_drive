# Nexus Drive: December 2026 simulations (after N46)

Engine: ngspice bundled with KiCad 10 (`sim/run_sims_dec.py`). Values come from the schematic; anything marked *assumption* is not on the schematic. Netlists are in `sim/out_dec/*.cir`.

Board model: ceramic bank C39–C74 ≈ 70 µF at 50 V (*assumption*, DC-bias derated from 169 µF), RC damper R61 0.1 Ω + C92–C99 ≈ 32 µF at 50 V (*assumption*, from 80 µF), C24–C26, C75/C76, FET Coss 4.5 nF (*assumption*), TVS D10 SMBJ51 class (cathode on V+). Battery: 25 mΩ (*assumption*) plus the lead inductance.

## B. Accidental hot-plug (no precharge)

A full 50.4 V pack is connected in one step, with no precharge. The table shows how much each part helps. **B4 is the board as drawn.**

| Lead L | Variant | Peak V+ | vs 80 V FETs | Peak battery current | Peak TVS current | TVS energy | R61 energy | Settles (±1 V) |
|---|---|---|---|---|---|---|---|---|
| 0.5 µH | B1 bank only | 81.5 V | ❌ -1.5 V | 484 A | 0.0 A | 0.0 mJ | 0.0 mJ | 154 µs |
| 0.5 µH | B2 bank + damper | 74.1 V | ⚠️ +5.9 V | 526 A | 0.0 A | 0.0 mJ | 34.0 mJ | 99 µs |
| 0.5 µH | B3 bank + TVS | 81.1 V | ❌ -1.1 V | 484 A | 7.0 A | 5.5 mJ | 0.0 mJ | 153 µs |
| 0.5 µH | B4 board as drawn | 73.8 V | ⚠️ +6.2 V | 526 A | 4.6 A | 3.5 mJ | 33.7 mJ | 99 µs |
| 1.0 µH | B1 bank only | 86.3 V | ❌ -6.3 V | 363 A | 0.0 A | 0.0 mJ | 0.0 mJ | 299 µs |
| 1.0 µH | B2 bank + damper | 79.8 V | ⚠️ +0.2 V | 403 A | 0.0 A | 0.0 mJ | 35.0 mJ | 224 µs |
| 1.0 µH | B3 bank + TVS | 85.6 V | ❌ -5.6 V | 363 A | 8.5 A | 11.6 mJ | 0.0 mJ | 298 µs |
| 1.0 µH | B4 board as drawn | 79.4 V | ⚠️ +0.6 V | 403 A | 6.5 A | 7.9 mJ | 34.2 mJ | 202 µs |
| 2.0 µH | B1 bank only | 90.1 V | ❌ -10.1 V | 269 A | 0.0 A | 0.0 mJ | 0.0 mJ | 600 µs |
| 2.0 µH | B2 bank + damper | 84.8 V | ❌ -4.8 V | 304 A | 0.0 A | 0.0 mJ | 35.5 mJ | 419 µs |
| 2.0 µH | B3 bank + TVS | 88.9 V | ❌ -8.9 V | 269 A | 9.7 A | 22.8 mJ | 0.0 mJ | 572 µs |
| 2.0 µH | B4 board as drawn | 84.0 V | ❌ -4.0 V | 304 A | 8.0 A | 16.9 mJ | 33.9 mJ | 418 µs |

Bank capacitance sweep, board as drawn, 1 µH lead (hot = less capacitance, cold or new = more):

| Bank at 50 V | Peak V+ | Peak TVS current |
|---|---|---|
| 50 µF | 79.2 V ⚠️ | 6.4 A |
| 70 µF | 79.4 V ⚠️ | 6.5 A |
| 90 µF | 79.1 V ⚠️ | 6.4 A |

![hot-plug](out_dec/B_hotplug_1uH.svg)

## C. RC damper (R61 + C92–C99)

**C1, bus impedance.** A 1 A test current at each frequency is pushed into V+, as the bridge would. The voltage it makes is the impedance. Without a damper, the battery lead and the ceramic bank form a resonance with a tall peak; the bridge's PWM current excites it if the PWM frequency is near that peak. Lower |Z| = calmer bus.

| Lead L | Variant | Resonance | Peak |Z| | |Z| at 15 kHz | |Z| at 20 kHz | |Z| at 30 kHz |
|---|---|---|---|---|---|---|
| 0.5 µH | no damper | 26.6 kHz | 287 mΩ | 75 mΩ | 136 mΩ | 227 mΩ |
| 0.5 µH | R61 0.1 Ω (as drawn) | 22.6 kHz | 158 mΩ | 83 mΩ | 142 mΩ | 105 mΩ |
| 1.0 µH | no damper | 18.8 kHz | 562 mΩ | 239 mΩ | 494 mΩ | 122 mΩ |
| 1.0 µH | R61 0.03 Ω | 15.7 kHz | 356 mΩ | 340 mΩ | 178 mΩ | 71 mΩ |
| 1.0 µH | R61 0.1 Ω (as drawn) | 15.8 kHz | 297 mΩ | 284 mΩ | 179 mΩ | 77 mΩ |
| 1.0 µH | R61 0.3 Ω | 17.2 kHz | 261 mΩ | 225 mΩ | 218 mΩ | 99 mΩ |
| 1.0 µH | R61 1 Ω | 18.8 kHz | 364 mΩ | 217 mΩ | 341 mΩ | 118 mΩ |
| 2.0 µH | no damper | 13.3 kHz | 1111 mΩ | 606 mΩ | 199 mΩ | 93 mΩ |
| 2.0 µH | R61 0.1 Ω (as drawn) | 11.1 kHz | 575 mΩ | 221 mΩ | 116 mΩ | 65 mΩ |

![impedance](out_dec/C1_impedance_1uH.svg)

**C2, PWM ripple and R61 heating.** The bridge's real switched current: three phases, centre-aligned SVPWM, modulation index 0.6 and power factor 1 (*assumption*, near the worst case for DC-link ripple). The phase currents are frozen at 0°, 15° and 30° electrical and the worst angle is shown. Battery 48 V. Measured over the last 0.5 ms, after start-up has settled. R61 is rated 1 W; pass if it stays under half of that.

| Phase current (peak) | PWM | Lead L | Variant | Bridge current: mean / ripple RMS | V+ ripple (pk-pk) | Battery current ripple (pk-pk) | R61 power |
|---|---|---|---|---|---|---|---|
| 20 A | 15 kHz | 1.0 µH | no damper | 9.0 A / 9.1 A | 3.56 V | 17.5 A | – |
| 20 A | 15 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 9.0 A / 9.1 A | 2.38 V | 12.1 A | 1.12 W ❌ |
| 20 A | 15 kHz | 1.0 µH | R61 0.3 Ω | 9.0 A / 9.1 A | 2.78 V | 14.4 A | 1.72 W ❌ |
| 20 A | 20 kHz | 1.0 µH | no damper | 9.0 A / 9.1 A | 2.35 V | 10.8 A | – |
| 20 A | 20 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 9.0 A / 9.9 A | 1.59 V | 5.0 A | 0.86 W ❌ |
| 20 A | 20 kHz | 1.0 µH | R61 0.3 Ω | 9.0 A / 9.1 A | 1.93 V | 7.7 A | 0.85 W ❌ |
| 20 A | 30 kHz | 1.0 µH | no damper | 9.0 A / 9.9 A | 1.26 V | 2.7 A | – |
| 20 A | 30 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 9.0 A / 9.9 A | 1.04 V | 2.2 A | 0.54 W ❌ |
| 20 A | 30 kHz | 1.0 µH | R61 0.3 Ω | 9.0 A / 9.9 A | 1.21 V | 2.6 A | 0.39 W ✅ |
| 62 A | 15 kHz | 1.0 µH | no damper | 27.9 A / 28.2 A | 11.05 V | 54.3 A | – |
| 62 A | 15 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 28.2 A | 7.38 V | 37.4 A | 10.75 W ❌ |
| 62 A | 15 kHz | 1.0 µH | R61 0.3 Ω | 27.9 A / 28.2 A | 8.63 V | 44.7 A | 16.57 W ❌ |
| 62 A | 15 kHz | 2.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 30.8 A | 6.23 V | 12.9 A | 8.91 W ❌ |
| 62 A | 20 kHz | 1.0 µH | no damper | 27.9 A / 28.2 A | 7.27 V | 33.3 A | – |
| 62 A | 20 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 30.8 A | 4.91 V | 15.6 A | 8.26 W ❌ |
| 62 A | 20 kHz | 1.0 µH | R61 0.3 Ω | 27.9 A / 28.2 A | 5.98 V | 23.8 A | 8.17 W ❌ |
| 62 A | 20 kHz | 2.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 30.8 A | 4.60 V | 7.1 A | 6.93 W ❌ |
| 62 A | 30 kHz | 1.0 µH | no damper | 27.9 A / 30.8 A | 3.92 V | 8.3 A | – |
| 62 A | 30 kHz | 1.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 30.8 A | 3.24 V | 6.7 A | 5.22 W ❌ |
| 62 A | 30 kHz | 1.0 µH | R61 0.3 Ω | 27.9 A / 30.8 A | 3.75 V | 7.9 A | 3.72 W ❌ |
| 62 A | 30 kHz | 2.0 µH | R61 0.1 Ω (as drawn) | 27.9 A / 30.8 A | 3.14 V | 3.2 A | 4.81 W ❌ |

![ripple](out_dec/C2_ripple_62A_20k.svg)

**C3, damper size (P11).** More 10 µF damper capacitors (R61 0.1 Ω): the hot-plug peak drops, but R61 takes a larger share of the PWM ripple and gets hotter. 20 kHz SVPWM, angle 0°.

| Damper caps | ≈ µF at 50 V | Hot-plug peak, 1 µH | Hot-plug peak, 2 µH | R61 at 20 A | R61 at 62 A |
|---|---|---|---|---|---|
| 8 × 10 µF (as drawn) | 32 µF | 79.4 V ⚠️ | 84.0 V ❌ | 0.86 W | 8.3 W |
| 16 × 10 µF | 64 µF | 73.1 V ⚠️ | 78.4 V ⚠️ | 1.46 W | 14.0 W |
| 24 × 10 µF | 96 µF | 68.5 V ✅ | 73.9 V ⚠️ | 1.77 W | 17.0 W |

## A. Power-up through a precharge

*Assumption:* the PDB precharge is a resistor that charges the bus, then a main contact closes across it (like an XT90-S anti-spark plug or a precharge relay). The lead is designing it, so the resistor and the close time are swept. Each drive ≈ 104 µF at 50 V and ≈ 3 W of logic load once V+ passes ≈ 30 V (*assumption*). 1 µH battery lead. τ = R × C is the charging time constant; after 5τ the bus is at 99 % of the battery voltage.

Pass if the peak stays under 56.7 V, so the TVS never conducts and nothing rings hard.

| R precharge | Drives | Contact closes at | τ | U7 starts at | V+ when contact closes | Peak V+ | Peak battery current | Peak resistor power | Resistor energy |
|---|---|---|---|---|---|---|---|---|---|
| 2.2 Ω | 1 | 5τ = 1.14 ms | 0.23 ms | 0.21 ms | 49.9 V | 50.7 V ✅ | 22 A | 1100 W | 0.13 J |
| 5 Ω | 1 | 5τ = 2.59 ms | 0.52 ms | 0.47 ms | 49.7 V | 50.8 V ✅ | 10 A | 500 W | 0.13 J |
| 10 Ω | 1 | 5τ = 5.18 ms | 1.04 ms | 0.94 ms | 49.4 V | 50.9 V ✅ | 8 A | 252 W | 0.13 J |
| 22 Ω | 1 | 5τ = 11.40 ms | 2.28 ms | 2.06 ms | 48.7 V | 51.4 V ✅ | 14 A | 115 W | 0.14 J |
| 2.2 Ω | 8 | 5τ = 9.12 ms | 1.82 ms | 1.67 ms | 48.9 V | 50.7 V ✅ | 25 A | 1124 W | 1.06 J |
| 5 Ω | 8 | 5τ = 20.72 ms | 4.14 ms | 3.77 ms | 47.5 V | 51.1 V ✅ | 50 A | 502 W | 1.11 J |
| 10 Ω | 8 | 5τ = 41.44 ms | 8.29 ms | 7.53 ms | 44.6 V | 51.8 V ✅ | 100 A | 253 W | 1.23 J |
| 22 Ω | 8 | 5τ = 91.17 ms | 18.23 ms | 16.62 ms | 35.0 V | 54.2 V ✅ | 266 A | 115 W | 1.86 J |
| 5 Ω | 1 | 1τ = 0.52 ms | 0.52 ms | 0.47 ms | 31.8 V | 60.9 V ❌ | 147 A | 500 W | 0.11 J |
| 5 Ω | 1 | 2τ = 1.04 ms | 0.52 ms | 0.47 ms | 43.3 V | 54.4 V ✅ | 56 A | 500 W | 0.13 J |
| 5 Ω | 1 | 3τ = 1.55 ms | 0.52 ms | 0.47 ms | 47.6 V | 52.0 V ✅ | 23 A | 500 W | 0.13 J |

![precharge](out_dec/A_precharge_5ohm_1drive.svg)

## D. Braking with the battery disconnected (hardware OV trip)

The battery is disconnected at full charge (50.4 V), then the motor brakes and pushes current into V+. The only thing that stops the rise is the hardware trip: VBUS_FAST (R55–R57, C89 1 nF, τ ≈ 4.5 µs) → COMP1 (17–31 ns) → TIM1 break → all low sides on (N43). Trip level 53 V (*assumption*, set by firmware). Break → FETs switched: 0.2 or 1 µs (*assumption*). "No trip" shows what happens if the trip is not configured.

| Braking current | Trip | Peak V+ | Delay from 53 V to bridge off | Time to reach 76 V (U7 limit) | Peak TVS current |
|---|---|---|---|---|---|
| 10 A | yes, +0.2 µs | 53.5 V ✅ | 4.7 µs | never | 0.0 A |
| 10 A | yes, +1 µs | 53.5 V ✅ | 5.5 µs | never | 0.0 A |
| 10 A | **no** | 73.1 V ⚠️ | – | never | 4.4 A |
| 30 A | yes, +0.2 µs | 54.3 V ✅ | 4.5 µs | never | 0.0 A |
| 30 A | yes, +1 µs | 54.5 V ✅ | 5.3 µs | never | 0.0 A |
| 30 A | **no** | 109.3 V ❌ | – | 94 µs | 16.4 A |
| 62 A | yes, +0.2 µs | 55.5 V ✅ | 4.0 µs | never | 0.0 A |
| 62 A | yes, +1 µs | 56.0 V ✅ | 4.8 µs | never | 0.0 A |
| 62 A | **no** | 166.4 V ❌ | – | 44 µs | 35.5 A |

![regen](out_dec/D_regen_30A.svg)

**D2, false trips.** Battery at 50.4 V (full), the bridge running with the real SVPWM current (as in C2, worst angle), board as drawn. "Seen by the trip" is VBUS_FAST converted back to bus volts, after the C89 filter. If it reaches the trip level, the drive shuts down during normal running.

| Phase current (peak) | PWM | Peak V+ | Peak seen by the trip | Margin to 53 V |
|---|---|---|---|---|
| 20 A | 15 kHz | 51.3 V | 51.0 V | ✅ +2.0 V |
| 20 A | 20 kHz | 51.0 V | 50.7 V | ✅ +2.3 V |
| 20 A | 30 kHz | 50.7 V | 50.4 V | ✅ +2.6 V |
| 62 A | 15 kHz | 53.1 V | 52.3 V | ⚠️ +0.7 V |
| 62 A | 20 kHz | 52.2 V | 51.3 V | ✅ +1.7 V |
| 62 A | 30 kHz | 51.3 V | 50.4 V | ✅ +2.6 V |
## E. Load steps

The bridge's average current jumps (the PWM ripple itself is in C2). A 1 µs edge is a worst case; a real current loop takes ~100 µs. **Step:** empty battery (36 V), does V+ stay above U7's turn-off (≈ 26.9 V, *assumption* from a 1.09 V EN/UVLO falling threshold, R51/R52)? **Release:** full battery (50.4 V), current suddenly stops; how high does V+ jump? Battery resistance 25 mΩ (good pack) or 100 mΩ (cold or nearly empty pack, *assumption*).

| Case | Battery | Current | Edge | Lead L | Battery R | Lowest V+ | Highest V+ | Final V+ | Settles (±0.5 V) |
|---|---|---|---|---|---|---|---|---|---|
| step | 36 V | 0 → 30 A | 1 µs | 1 µH | 25 mΩ | 33.0 V ✅ | 36.5 V | 35.2 V | 89 µs |
| step | 36 V | 0 → 62 A | 1 µs | 1 µH | 25 mΩ | 29.8 V ✅ | 37.1 V | 34.4 V | 123 µs |
| step | 36 V | 0 → 30 A | 1 µs | 2 µH | 25 mΩ | 31.8 V ✅ | 37.6 V | 35.3 V | 216 µs |
| step | 36 V | 0 → 62 A | 1 µs | 2 µH | 25 mΩ | 27.3 V ⚠️ | 39.2 V | 34.5 V | 306 µs |
| step | 36 V | 0 → 30 A | 1 µs | 1 µH | 100 mΩ | 32.3 V ✅ | 36.0 V | 33.0 V | 34 µs |
| step | 36 V | 0 → 62 A | 1 µs | 1 µH | 100 mΩ | 28.3 V ⚠️ | 36.0 V | 29.8 V | 41 µs |
| step | 36 V | 0 → 30 A | 1 µs | 2 µH | 100 mΩ | 31.2 V ✅ | 36.0 V | 33.0 V | 52 µs |
| step | 36 V | 0 → 62 A | 1 µs | 2 µH | 100 mΩ | 26.0 V ❌ | 36.0 V | 29.8 V | 95 µs |
| step | 36 V | 0 → 62 A | 100 µs | 2 µH | 100 mΩ | 29.0 V ✅ | 36.0 V | 29.8 V | 126 µs |
| release | 50.4 V | 30 → 0 A | 1 µs | 2 µH | 25 mΩ | 48.1 V | 53.8 V ⚠️ OV trip | 50.4 V | 216 µs |
| release | 50.4 V | 30 → 0 A | 100 µs | 2 µH | 25 mΩ | 49.6 V | 51.0 V ✅ | 50.4 V | 63 µs |
| release | 50.4 V | 62 → 0 A | 1 µs | 2 µH | 25 mΩ | 45.6 V | 57.5 V ❌ | 50.4 V | 306 µs |
| release | 50.4 V | 62 → 0 A | 100 µs | 2 µH | 25 mΩ | 48.8 V | 51.6 V ✅ | 50.4 V | 159 µs |

![step](out_dec/E_step_36V_30A.svg)

## F. Sensing circuits at the extremes

**F1, bus voltage dividers** (VBUS R24–R26 with C31 100 nF; VBUS_FAST R55–R57 with C89 1 nF; the phase dividers use the same ratio 0.04498). Pin clamp diodes to +3.3 V and GND (*assumption*). ADC full scale = 73.4 V.

| V+ | ADC pin | ADC code | Current into the pin clamp |
|---|---|---|---|
| 36 V | 1.619 V ✅ | 2009 | 0 µA |
| 48 V | 2.159 V ✅ | 2679 | 0 µA |
| 50.4 V | 2.267 V ✅ | 2813 | 0 µA |
| 53 V | 2.384 V ✅ | 2958 | 0 µA |
| 60 V | 2.699 V ✅ | 3349 | 0 µA |
| 73.4 V | 3.301 V ⚠️ | 4095 | 0 µA |
| 80 V | 3.598 V ⚠️ | 4095 | 0 µA |
| 90 V | 3.954 V ⚠️ | 4095 | 21 µA |

Resolution: 17.9 mV of bus voltage per ADC step. The 53 V trip level is 2.384 V at PA1.

**F2, current-sense range** (0.5 mΩ shunts R14, DRV8353 amplifier, VREF 3.3 V, linear output 0.25–3.05 V). A saturated output means the firmware sees a wrong (too small) current.

| Phase current | Output, gain 20 | Output, gain 40 |
|---|---|---|
| -80 A | 0.850 V ✅ | 0.250 V ❌ saturated |
| -70 A | 0.950 V ✅ | 0.250 V ❌ saturated |
| -62 A | 1.030 V ✅ | 0.410 V ✅ |
| -20 A | 1.450 V ✅ | 1.250 V ✅ |
| +0 A | 1.650 V ✅ | 1.650 V ✅ |
| +20 A | 1.850 V ✅ | 2.050 V ✅ |
| +62 A | 2.270 V ✅ | 2.890 V ✅ |
| +70 A | 2.350 V ✅ | 3.050 V ❌ saturated |
| +80 A | 2.450 V ✅ | 3.050 V ❌ saturated |

Gain 40: ±70 A range, 40 mA per ADC step. Gain 20: ±140 A, 81 mA per step.

**F3, temperature inputs** (10 kΩ pull-up to +3VA, 10 kΩ NTC, B = 3380 *assumed*; motor channel has R39 1 kΩ in series).

| True temp | FET NTC pin | FET resolution | Motor pin | Motor reading, R39 ignored | Motor reading, R39 subtracted |
|---|---|---|---|---|---|
| -40 °C | 3.166 V | 0.098 °C/step | 3.166 V | -40.1 °C | -40.0 °C |
| -20 °C | 2.912 V | 0.045 °C/step | 2.917 V | -20.3 °C | -20.0 °C |
| 0 °C | 2.437 V | 0.028 °C/step | 2.459 V | -0.8 °C | -0.0 °C |
| 25 °C | 1.650 V | 0.026 °C/step | 1.728 V | 22.5 °C | 25.0 °C |
| 80 °C | 0.482 V | 0.072 °C/step | 0.704 V | 63.8 °C | 80.0 °C |
| 120 °C | 0.200 V | 0.196 °C/step | 0.466 V | 81.4 °C | 120.0 °C |
| 150 °C | 0.112 V | 0.390 °C/step | 0.393 V | 88.9 °C | 150.0 °C |

