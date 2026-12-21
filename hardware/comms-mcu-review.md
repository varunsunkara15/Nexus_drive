# Communications and MCU reference

Current design of the communications, MCU and sensing parts of Nexus Drive. The review history is in the README and the git log.

## Key part choices

| Part | Choice and reason |
| --- | --- |
| FL1, CAN choke | TDK ACT1210D-510-2P-TL00 (51 µH, CAN-FD rated). Windings 1–4 = CANH, 2–3 = CANL. [TDK ACT1210D](https://product.tdk.com/en/search/emc/emc/cmf_cmc/info?part_no=ACT1210D-510-2P-TL00) |
| CAN termination | 120 Ω (R3) through JP2. Close JP2 only on the two drives at the physical bus ends; unpowered, CANH–CANL should read about 60 Ω. Revisit split termination only if the harness fails EMC testing. |
| Y1, crystal | Abracon ABM8-16.000MHZ-9-D1G-T: 16 MHz, 9 pF load, ±10 ppm, −40 to +85 °C. C1/C3 = 10 pF C0G (5 pF in series + about 4 pF stray). Start-up margin gm_crit ≈ 0.41 mA/V against 1.5 mA/V max (DS12288 Table 41). [ABM8](https://abracon.com/Resonators/abm8.pdf) · [ST AN2867](https://www.st.com/resource/en/application_note/cd00221665-oscillator-design-guide-for-stm8afals-stm32-mcus-and-mpus-stmicroelectronics.pdf) |
| D7, motor NTC ESD | Nexperia PESD5V0S1BA,115 (5 V bidirectional, SOD-323). [Datasheet](https://assets.nexperia.com/documents/data-sheet/PESD5V0S1BA.pdf) |
| U6, MA702 | 3 × 3 mm QFN on the bottom side, centred over the motor shaft magnet (the footprint is the KiCad library one, mirrored). Review land and stencil pattern with the fabricator. [MA702](https://www.monolithicpower.com/en/documentview/productdocument/index/version/2/document_type/Datasheet/lang/en/sku/MA702GQ-Z/) |
| F1/F2, encoder feeds | 100 mA hold PTCs. A hard short on an encoder cable may reset the MCU before they trip; accepted for the prototype. |

## Connectors

### J2, SWD debug

Standard ARM Cortex 10-pin header (Samtec FTSH-105-01-L-DV-K: 2 × 5, 1.27 mm, keyed shroud). Any probe with a 10-pin Cortex Debug cable plugs in directly. The plug enters from above the board: check clearance in the actuator. VTref only tells the probe the logic level, so the board must be powered.

| J2 pin | Signal | STM32 |
| --- | --- | --- |
| 1 | VTref (+3V) | — |
| 2 | SWDIO | PA13 |
| 3, 5, 9 | GND | — |
| 4 | SWCLK | PA14 |
| 6 | SWO (not connected) | PB3 is used by SPI1 |
| 7 | Key (no pin) | — |
| 8 | TDI (not connected) | SWD only |
| 10 | nRESET | NRST |

### J3 (CAN) and J5 (sensors)

| Header | Board header and mating housing | Pin assignment |
| --- | --- | --- |
| J3, CAN | 2.00 mm JST PH S6B-PH-K-S with PHR-6 | Bus in: 1 CANH, 2 CANL, 3 GND. Bus out: 4 CANH, 5 CANL, 6 GND |
| J5, external encoder 2 | 1.25 mm JST GH SM14B-GHS-TB with GHR-14V-S | 1 fused +3V (F1), 2 SPI3 SCK, 3 MISO, 4 MOSI, 5 CS, 6 GND |
| J5, external encoder 1 | Same 14-position housing | 7 fused +3V (F2), 8 SPI2 SCK, 9 MISO, 10 MOSI, 11 CS, 12 GND |
| J5, motor thermistor | Same 14-position housing | 13 NTC input, 14 GNDA return |

J3 passes the bus through the board: the cable from the previous joint goes to pins 1–3 and the cable to the next joint to pins 4–6 (each cable keeps its own GND wire, because a PH crimp takes one wire). J5 pin 13 reaches the motor-temperature divider through R39; D7 clamps the cable side to GNDA. U3 and U4 (USBLC6-4SC6) protect the encoder signals under J5, and every SPI line has a 22 Ω series resistor. Still to confirm for the harness: which two wires of the motor's Hall/temperature lead are the NTC, and whether one is shared with Hall GND. [JST PH](https://www.jst-mfg.com/product/pdf/eng/ePH.pdf) · [JST GH](https://www.jst.com/wp-content/uploads/2025/06/eGH.pdf)

## On-board Bluetooth (U10)

Microchip BM78SPPS5MC2 (Classic SPP + BLE, transparent UART, integral antenna), fitted on every board. U11 (TLV70036, 3.6 V) powers it from +5V, because BAT_IN needs 3.3–4.2 V. Default 115200 baud.

| BM78 signal | STM32 pin | CubeMX label | Use |
| --- | --- | --- | --- |
| HCI_RXD | PB10 | USART3_TX | Data to the module |
| HCI_TXD | PE15 | USART3_RX | Data from the module |
| P1_5 STATUS_IND_1 | PB11 | BT_STATUS1 | Status input (pull-down) |
| P0_4 STATUS_IND_2 | PD9 | BT_STATUS2 | Status input (pull-down) |
| P2_0 | PA15 | BT_MODE | Output, high = application mode |
| RST_N | PB4 | BT_RST_N | Output, low resets the module |
| P3_3 UART_RX_IND | PD2 | BT_RX_IND | Output, idle high |

D12 (yellow) shows the module's LED1 status. JP3 ties EAN low for application mode; to reflash, cut JP3 and pull P2_4 low. TP4–TP10 give direct UART access for configuration (hold U1 in reset). PCB: antenna at the board edge, no copper on any layer under it, metal at least 15 mm away.

## Indicators

| Indicator | Circuit | Behaviour |
| --- | --- | --- |
| D8, 3V3 | Green 150060VS75000 with R40 (1 kΩ) on +3V | On whenever the logic rail is powered. |
| D9, STAT | Common-anode RGB 150080M153000 on +5V (green/blue Vf up to 3.9 V). PB6 red via R41 1 kΩ, PB7 green via R42 1.5 kΩ, PB9 blue via R43 390 Ω. | Blue idle, cyan ready, a 250 ms green pulse once a second while running, red fault. |

PB6/PB7/PB9 are open-drain (PB7/PB9 are FT_f, PB6 is FT_c, 5.5 V abs max): never set them push-pull. Keep the CubeMX SYS setting "Disable Dead Battery Signals" on, otherwise PB6 and PB4 get UCPD pull-downs. Call `NexusStatusLed_Update(state, HAL_GetTick())` periodically after GPIO initialization (`firmware/Core/Src`, `firmware/Core/Inc`). [D8](https://www.we-online.com/components/products/datasheet/150060VS75000.pdf) · [D9](https://www.we-online.com/components/products/datasheet/150080M153000.pdf)

## CAN bus load

Message plan per drive (ODrive-style): set_input_pos 1 kHz (controller to drive), encoder estimates 1 kHz, torques 100 Hz and heartbeat 100 Hz (drive to controller), about 2200 frames per second. Target: 7–8 drives per bus. Estimates for 8-byte frames with 11-bit IDs, including worst-case stuff bits:

| Bus | Time per frame | Load, 1 drive | Load, 8 drives |
| --- | --- | --- | --- |
| Classic CAN 1 Mbit/s | ~125 µs | ~28 % | ~220 % (impossible) |
| CAN-FD 1 / 5 Mbit/s (TCAN1042GV limit) | ~54 µs | ~12 % | ~95 % |
| CAN-FD 1 / 8 Mbit/s (needs an 8 Mbit/s transceiver) | ~46 µs | ~10 % | ~81 % |

Keep each bus below about 60–70 % load. Arbitration, ACK and inter-frame bits always run at the 1 Mbit/s nominal rate, so a faster data phase helps little with short frames. Options: one packed 64-byte command frame per cycle carrying all setpoints, with one reply per drive carrying position, velocity and torque (~65–70 % on one bus); two buses of four drives (~48 % each); or lower update rates. The protocol is now drafted in [docs/can-protocol.md](../docs/can-protocol.md): one bus per leg (5 drives), one broadcast SETPOINT plus one STATUS per drive, about 57 % worst case at 1 / 2.5 Mbit/s. The CubeMX FDCAN1 setting is already 1 Mbit/s nominal and 5 Mbit/s data with bit-rate switching.

## Firmware and first-board checks

- **Pin start-up levels:** all encoder chip selects and `DRV_nCS` start high, `GATE_EN` low, and CAN standby high until FDCAN is initialized (R2 holds STB low during MCU reset).
- **External SPI:** start at 625 kHz (160 MHz clock / 256). Raise SCK only after checking each encoder's SPI mode with the real cables and the motor switching.
- **Motor temperature:** RO80 and RO100 use a 10 kΩ NTC, B = 3950. The NTC plus R39 (1 kΩ) form the lower leg of the divider against R35 (10 kΩ), all on +3VA. With `r` = ADC reading ÷ full scale: `R_NTC = 10 kΩ × r / (1 − r) − 1 kΩ`, then `T = 1 / (1/298.15 + ln(R_NTC / 10 kΩ) / 3950) − 273.15` °C. Expect about 1.73 V at 25 °C, 0.48 V at 100 °C, 0.41 V at 120 °C. Handle out-of-range readings (open or shorted sensor) as a fault.
- **Current sensing:** the DRV8353S gain is set over SPI: 20 (±140 A) for bring-up, 40 (±70 A) once motor currents are known (0.5 mΩ shunts, ±1.4 V swing). VREF is on +3V while the ADC uses +3VA, so calibrate each channel's offset at start-up with the gates off.
- **Bus voltage:** agree the overvoltage trip (about 56–58 V) and regen limits with the power owner before enabling braking.
