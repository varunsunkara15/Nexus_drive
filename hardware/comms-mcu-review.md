# Communications and MCU review follow-up

This records the hardware and CubeMX decisions for the [23 November schematic review](https://github.com/varunsunkara15/Nexus_drive/blob/9ac35e0/README.md#schematic-review-23-nov-2026). Updated 30 November 2026 for the on-board Bluetooth, the J3 CAN pass-through, the D9 supply and the Y1 crystal (details in `CHANGES_bluetooth.txt`).

| Item | Resolution |
| --- | --- |
| N3, FL1 | TDK ACT1210D-510-2P-TL00 (51 µH; changed from the 100 µH ACT1210D-101 on 30 Nov for CAN-FD data rates). The TDK circuit drawing shows windings 1–4 and 2–3. The schematic and PCB use 1–4 for CANH and 2–3 for CANL. [TDK ACT1210D series](https://product.tdk.com/en/search/emc/emc/cmf_cmc/info?part_no=ACT1210D-510-2P-TL00) |
| N8, J1 | Superseded. J1 and the external HC-05 were removed on 27 Nov; an on-board Microchip BM78 (U10) now sits on USART3. See "On-board Bluetooth" below. |
| N12, J5 | F1 and F2 provide 100 mA hold PTC protection on the encoder feeds. Both fuse inputs are routed to the logic rail. Both SPI buses are routed through their series resistors. Both SPI ports start at 625 kHz with 160 MHz peripheral clocks and a /256 divider. Check cable signal integrity and verify whether a cable fault resets the MCU. If continuous MCU operation is required during an encoder short, size an isolated feed or a current-limited switch with the power owner, using the actual encoder loads. |
| N15, U6 | The installed KiCad library and saved board agree on the pad geometry and pin orientation. The PCB uses a 3 × 3 mm QFN, 0.50 mm pitch, and a grounded 1.70 mm exposed pad with four paste apertures. The KiCad perimeter lands are 0.825 × 0.25 mm. Review the assembly land and stencil pattern with the fabricator when freezing the build. [MPS MA702 package drawing](https://www.monolithicpower.com/en/documentview/productdocument/index/version/2/document_type/Datasheet/lang/en/sku/MA702GQ-Z/) |
| N17, Y1 | Y1 is now Abracon ABM8-16.000MHZ-9-D1G-T: 16 MHz, 9 pF load, ±10 ppm, rated −40 to +85 °C. The earlier ABM8-16.000MHZ-10-1-U-T was rated only −10 to +60 °C, too low inside an actuator. C1 and C3 are 10 pF C0G: 5 pF in series plus about 4 pF stray gives 9 pF. Start-up margin: gm_crit = 4 × 70 Ω × (2π × 16 MHz)² × (3 pF + 9 pF)² ≈ 0.41 mA/V, below the 1.5 mA/V maximum in DS12288 Table 41. Check start-up and frequency on assembled hardware, using a buffered clock output for the frequency check. [Abracon ABM8 datasheet](https://abracon.com/Resonators/abm8.pdf) · [ST AN2867](https://www.st.com/resource/en/application_note/cd00221665-oscillator-design-guide-for-stm8afals-stm32-mcus-and-mpus-stmicroelectronics.pdf) |
| N18, CAN termination | Retain the 120 Ω resistor and JP2 for this revision. Close JP2 only when this board terminates a physical bus end. Two 120 Ω end terminations should measure about 60 Ω across CANH/CANL with the bus unpowered. Revisit split termination with the system owner if the full harness fails EMC testing. [TI TCAN1042-Q1 layout examples](https://www.ti.com/lit/ds/symlink/tcan1042gv-q1.pdf) |
| N25 (27 Nov review), J3 | J3 is now a 6-pin JST PH S6B-PH-K-S. Pins 1–3 (CANH, CANL, GND) are bus in and pins 4–6 are bus out, joined on the board, so the bus passes through each drive with no harness branch (stub). Each cable keeps its own GND wire, because a PH crimp takes one wire. |
| D7, motor NTC protection | Selected Nexperia PESD5V0S1BA,115, a 5 V bidirectional ESD diode in SOD323 that matches the fitted footprint. [Nexperia datasheet](https://assets.nexperia.com/documents/data-sheet/PESD5V0S1BA.pdf) |
| N24, C20 return | Keep C20 between DVDD (U5 pin 38) and the local power ground (U5 pin 39, `GNDPWR`). TI’s pin table calls out GND for this capacitor. [TI DRV8353 pin table](https://www.ti.com/lit/ds/symlink/drv8353.pdf#page=6) |

## Debug and communications cables

J2 is the standard ARM Cortex 10-pin debug header (Samtec FTSH-105-01-L-DV-K: 2 × 5, 1.27 mm, keyed shroud), changed on 30 Nov from a custom 1 × 5 header. Any probe with a 10-pin Cortex Debug cable plugs in directly; the key stops the cable going in backwards. The plug now enters from above the board: check clearance in the actuator assembly. Feed probe VTref from J2.1; the board must be powered, because VTref only tells the probe the logic level.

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


### On-board Bluetooth (replaces J1 and the HC-05)

U10 is a Microchip BM78SPPS5MC2 (Classic SPP + BLE, transparent UART, integral antenna). U11 (TLV70036, 3.6 V) powers it from +5V, because BAT_IN needs 3.3–4.2 V. It runs at 115200 baud by default.

| BM78 signal | STM32 pin | CubeMX label | Use |
| --- | --- | --- | --- |
| HCI_RXD | PB10 | USART3_TX | Data to the module |
| HCI_TXD | PE15 | USART3_RX | Data from the module |
| P1_5 STATUS_IND_1 | PB11 | BT_STATUS1 | Status input (pull-down) |
| P0_4 STATUS_IND_2 | PD9 | BT_STATUS2 | Status input (pull-down) |
| P2_0 | PA15 | BT_MODE | Output, high = application mode |
| RST_N | PB4 | BT_RST_N | Output, low resets the module |
| P3_3 UART_RX_IND | PD2 | BT_RX_IND | Output, idle high |

D12 (yellow) shows the module's LED1 status. JP3 ties EAN low for application mode. TP4–TP10 give direct UART access for configuration and reflashing. PA15 and PB4 are free because debug is Serial Wire only.

### Actuator harness revision, 24 November 2026

Both board headers mount on the front and accept the plug parallel to the PCB. J3 faces the right edge and J5 faces the top edge in the KiCad front view. Use the header's pin-1 mark to map the mating housing. Check the plugged-in housings, latch access, wire bends and LED sight lines in the actuator assembly before releasing the harness.

| Header | Board header and mating housing | Pin assignment |
| --- | --- | --- |
| J3, CAN | 2.00 mm JST PH S6B-PH-K-S with PHR-6 (changed 30 Nov) | Bus in: 1 CANH, 2 CANL, 3 GND. Bus out: 4 CANH, 5 CANL, 6 GND |
| J5, external encoder 2 | 1.25 mm JST GH SM14B-GHS-TB with GHR-14V-S | 1 fused +3V (F1), 2 SPI3 SCK, 3 MISO, 4 MOSI, 5 CS, 6 GND |
| J5, external encoder 1 | Same 14-position housing | 7 fused +3V (F2), 8 SPI2 SCK, 9 MISO, 10 MOSI, 11 CS, 12 GND |
| J5, motor thermistor | Same 14-position housing | 13 NTC input, 14 GNDA return |

J3 passes the bus through the board: wire the cable from the previous joint to pins 1–3 and the cable to the next joint to pins 4–6. Close JP2 only on the two drives at the physical bus ends. J5 pin 13 reaches the motor-temperature divider and STM32 through R39. D7 clamps the cable side to GNDA. U3 and U4 protect the encoder signals directly under J5. [JST PH drawing](https://www.jst-mfg.com/product/pdf/eng/ePH.pdf) · [JST GH drawing](https://www.jst.com/wp-content/uploads/2025/06/eGH.pdf)

KiCad connectivity confirms all eight STM32 encoder signals reach J5 through their series resistors. J5 pins 2 through 5 reach SPI3 clock, MISO, MOSI and chip select through R20 through R23. Pins 8 through 11 reach the corresponding SPI2 signals through R8 through R11. The final board check reports zero DRC violations, 115 open connections across the board and zero schematic parity issues. Cable signal integrity still requires testing on the assembled board.

### Drive indicators

| Indicator | Circuit | Behaviour |
| --- | --- | --- |
| D8, 3V3 | Green 150060VS75000 with R40 (1 kΩ) | Lights when the regulated logic rail is powered, including during MCU reset. |
| D9, STAT | Common-anode 150080M153000 on +5V (moved from +3V on 30 Nov: green and blue Vf is up to 3.9 V). PB6 sinks red through R41 (1 kΩ), PB7 sinks green through R42 (1.5 kΩ), and PB9 sinks blue through R43 (390 Ω). The pins are open-drain; PB7 and PB9 are 5 V tolerant (FT_f), PB6 is FT_c (5.5 V abs max). | Blue idle, cyan ready, a 250 ms green pulse once a second while running, red fault. |

CubeMX configures the three GPIOs as open-drain outputs, released (high) at initialization. Never set them push-pull. The SYS setting "Disable Dead Battery Signals" must stay on: otherwise PB6 and PB4 get UCPD pull-downs. After generating the application, call `NexusStatusLed_Update(state, HAL_GetTick())` periodically following GPIO initialization and supply the actual drive state, giving faults precedence. The source and header are in `firmware/Core/Src` and `firmware/Core/Inc`. Verify brightness and colour balance with the housing fitted. [D8 datasheet](https://www.we-online.com/components/products/datasheet/150060VS75000.pdf) · [D9 datasheet](https://www.we-online.com/components/products/datasheet/150080M153000.pdf)

## CAN bus load (30 Nov 2026)

Message plan per drive (ODrive-style): set_input_pos 1 kHz (controller to drive), encoder estimates 1 kHz, torques 100 Hz and heartbeat 100 Hz (drive to controller), about 2200 frames per second. The target is 7–8 drives per bus. All figures are estimates for 8-byte frames with 11-bit IDs, including worst-case stuff bits.

| Bus | Time per frame | Load, 1 drive | Load, 8 drives |
| --- | --- | --- | --- |
| Classic CAN 1 Mbit/s | ~125 µs | ~28 % | ~220 % (impossible) |
| CAN-FD 1 / 5 Mbit/s (TCAN1042GV limit) | ~54 µs | ~12 % | ~95 % |
| CAN-FD 1 / 8 Mbit/s (needs an 8 Mbit/s transceiver) | ~46 µs | ~10 % | ~81 % |

Keep each bus below about 60–70 % load. The arbitration, ACK and inter-frame bits run at the 1 Mbit/s nominal rate, so a faster data phase helps little with short frames. Options: two buses of four drives at 1 / 5 Mbit/s (~48 % each); one packed 64-byte command frame per cycle carrying all setpoints, with one reply per drive carrying position, velocity and torque (~65–70 % on one bus); or lower update rates. The board hardware (TCAN1042GV, FL1 51 µH) supports CAN-FD up to 5 Mbit/s data either way.

## Firmware and first-board checks

- The CubeMX pinout starts all encoder chip selects and `DRV_nCS` high, starts `GATE_EN` low, and requests CAN standby high until firmware initializes FDCAN and drives it low. These are GPIO initialization levels. The hardware pulls CAN_STB low during MCU reset. Check the generated initialization and the pin levels on the prototype.
- Start CAN with the robot controller’s agreed nominal and data bit rates. Verify transmit and receive with the actual termination and harness. Check external encoder transactions with each selected encoder’s SPI mode, cable and motor switching conditions before increasing SCK.
- For N7, the motor NTC and R39 (1 kΩ) form the lower leg of the divider against R35 (10 kΩ). With the ADC and divider sharing +3VA, let `r` be the corrected ADC reading divided by full scale. Use `R_NTC = 10 kΩ × r / (1 − r) − 1 kΩ`, handling out-of-range and near-full-scale readings before applying the NTC curve. The RO80 and RO100 sensors are 10 kΩ NTC, B = 3950 (confirmed 1 Dec): `T = 1 / (1/298.15 + ln(R_NTC / 10 kΩ) / 3950) − 273.15` °C. Expected ADC voltage is about 1.73 V at 25 °C, 0.48 V at 100 °C and 0.41 V at 120 °C.
- For N9 and N11, choose current-sense gain in the motor profile and calibrate each ADC channel at zero phase current, with PWM outputs off and the sense amplifiers powered. Use the measured offset in conversion. With a 0.5 mΩ shunt, gains 40 and 20 yield approximately ±70 A and ±140 A at ±1.4 V of amplifier swing. Confirm shunt value, ADC range and gain on hardware.
- For N10 and N23, confirm the gate-drive supply budget before choosing the PWM frequency. Agree the bus-voltage thresholds and the regenerative current response with the power owner before enabling braking. Verify the VBUS measurement and fault response during controlled bring-up.
- N21 still needs rail sources and a current budget. Give the power owner loads for the TCAN1042 5 V supply and 3.3 V VIO, MCU, onboard encoder, both external encoders and the BM78 (about 45 mA peak from +5V through U11). Complete N20–N23 before committing further copper routing around the power stage.