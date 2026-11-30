# Nexus Drive: SPICE simulation results

Simulated with the ngspice engine bundled in KiCad 10 (`sim/run_sims.py`). Values come from the schematic; anything marked *assumption* is not on the schematic.

## 1. Battery hot-plug and the DC link (N22, N23)

Battery 50.4 V stepped onto the board through 25 mΩ and the lead inductance (*assumptions*). Board side: C24–C26 (0.1 µF each), FET Coss (*assumed* 4.5 nF total). Proposed parts: ceramic bank = moteus 36 × 4.7 µF derated to 70 µF at 50 V; bulk = 470 µF electrolytic, 80 mΩ ESR; TVS = SMBJ51A-class (≈82 V clamp at 7 A).

| Lead L | Case | Peak V+ | Margin to 80 V | Peak inrush |
|---|---|---|---|---|
| 0.5 µH | A: as drawn (3x0.1uF) | 99.0 V | ❌ -19.0 V | 39 A |
| 0.5 µH | B: + ceramic bank | 81.6 V | ❌ -1.6 V | 481 A |
| 0.5 µH | C: + bank + 470uF electrolytic | 50.4 V | ✅ +29.6 V | 576 A |
| 0.5 µH | D: as drawn + SMBJ51A TVS | 74.3 V | ⚠️ +5.7 V | 42 A |
| 0.5 µH | E: C + SMBJ51A TVS | 50.0 V | ✅ +30.0 V | 579 A |
| 0.5 µH | F: schematic now (bank + 2x100uF + TVS) | 59.9 V | ✅ +20.1 V | 523 A |
| 1.0 µH | A: as drawn (3x0.1uF) | 99.5 V | ❌ -19.5 V | 27 A |
| 1.0 µH | B: + ceramic bank | 86.4 V | ❌ -6.4 V | 361 A |
| 1.0 µH | C: + bank + 470uF electrolytic | 51.2 V | ✅ +28.8 V | 477 A |
| 1.0 µH | D: as drawn + SMBJ51A TVS | 68.1 V | ✅ +11.9 V | 31 A |
| 1.0 µH | E: C + SMBJ51A TVS | 50.7 V | ✅ +29.3 V | 481 A |
| 1.0 µH | F: schematic now (bank + 2x100uF + TVS) | 60.4 V | ✅ +19.6 V | 410 A |

The large inrush in cases B/C/E is the no-precharge worst case; in practice it is limited by connector arcing, or removed by the PDB precharge / an anti-spark connector.

![hotplug](out/hotplug.svg)

## 2. Bus and phase voltage dividers

- Ratio 4.7k / 104.5k = **0.04498**: 50.4 V → **2.267 V** at the ADC; full scale (3.3 V) = **73.4 V**; 17.9 mV per LSB.
- Source impedance 4.49 kΩ. VBUS filter (C31 100 nF): f₋₃dB = **355 Hz** (τ = 449 µs). Phase filters (C33/36/37 10 nF): f₋₃dB = **3.55 kHz**.
- Hot-plug ring (case A, peak 99.0 V on V+) is invisible on the VBUS pin: after 400 µs the pin has only charged to **1.337 V** (τ = 449 µs) and never shows the spike. The ADC can't see µs-scale spikes, so firmware OV detection only covers slow regen pump-up — the spike has to be handled by hardware (bulk cap / TVS).
- 30 kHz, 50 % PWM on a phase: VPH settles to 1.134 V average with **415 mV p-p ripple** (515 LSB). Sample VPH synchronised to the PWM centre, or treat it as the average phase voltage only.

![bode](out/divider_bode.svg)

## 3. Current-sense filter (R17–R19 22 Ω, C27–C29 1 nF) and ADC sampling

- RC τ = 22 ns, f₋₃dB = 7.2 MHz. A 1 V step at the filter input settles to ½ LSB in **172 ns** — the filter is not what limits sampling.
- ADC sample-and-hold (5 pF, *assumed* 1 kΩ switch, 42.5 MHz ADC clock, hold cap starting from 0 V — worst case):

| Sample time | Time | Kick on 1 nF | Error at end of sample |
|---|---|---|---|
| 2.5 cycles | 59 ns | 8.5 mV | ❌ 1.94 LSB |
| 6.5 cycles | 153 ns | 8.5 mV | ✅ 0.03 LSB |
| 12.5 cycles | 294 ns | 8.5 mV | ✅ 0.00 LSB |
| 24.5 cycles | 576 ns | 8.5 mV | ✅ 0.00 LSB |

- This only models the 22 Ω/1 nF filter driven by an ideal source. The DRV8353 amplifier's own settling time (datasheet t_SET, longer at gain 40) will dominate; leave ≥ that much time between a PWM edge and the ADC trigger.
- Gain vs. range with the 0.5 mΩ shunts and VREF = 3.3 V (linear swing ≈ VREF/2 − 0.25 V):

| CSA gain | ±Full scale | Resolution |
|---|---|---|
| 5 | ±560 A | 322 mA/LSB |
| 10 | ±280 A | 161 mA/LSB |
| 20 | ±140 A | 81 mA/LSB |
| 40 | ±70 A | 40 mA/LSB |

  For the RO80 (~50 A peak) and RO100 (~62 A peak), gain 40 (±70 A) gives the best resolution with ~10 % headroom on the RO100; use gain 20 for anything bigger.

![csa](out/csa_step.svg)

## 4. Temperature inputs (TH1/TH2 with R27/R31, motor NTC via R35 + R39)

10 kΩ pull-up to +3VA, 10 kΩ NTC (*assumed* B = 3380). Motor channel has R39 (1 kΩ) in series.

| True temp | FET NTC pin | FET resolution | Motor pin | Motor reading, 1k ignored | Motor reading, 1k subtracted |
|---|---|---|---|---|---|
| 25 °C | 1.650 V | 0.026 °C/LSB | 1.728 V | **22.5 °C** | 25.0 °C |
| 60 °C | 0.769 V | 0.045 °C/LSB | 0.949 V | **50.9 °C** | 60.0 °C |
| 80 °C | 0.482 V | 0.072 °C/LSB | 0.704 V | **63.8 °C** | 80.0 °C |
| 100 °C | 0.307 V | 0.119 °C/LSB | 0.555 V | **73.9 °C** | 100.0 °C |
| 120 °C | 0.200 V | 0.196 °C/LSB | 0.466 V | **81.4 °C** | 120.0 °C |
| 150 °C | 0.112 V | 0.390 °C/LSB | 0.393 V | **88.9 °C** | 150.0 °C |

- Resolution is fine everywhere that matters (≤ 0.1 °C/LSB up to ~120 °C).
- **Motor NTC: not subtracting R39 makes the reading tens of °C low when hot** — a motor at 120 °C would read well under 100 °C, so over-temperature protection would trip late. The firmware correction noted in the README (N7) is mandatory, and the motor's real NTC B-value must be used.

![ntc](out/ntc.svg)
