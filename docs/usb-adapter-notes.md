# Nexus Drive and the USB-CAN adapter

What the USB-CAN adapter work means for the **Nexus Drive**: the current situation, items to fix on the drive, and things that may change later. The adapter lives in its own repo (`Haiendro/Nexus_usb_can`, local folder `d:/NEXUS 26-27/Usb Adapter`); its README holds the full design and the lead's review.

Started 16 Dec 2026; **last updated 19 Dec 2026** (deep check of all items; see the adapter README, *Check of open items*). When an item is done, tick it here and move it into the drive README at the next commit. When the situation changes, update *Current situation* and *What might change*.

## Current situation (19 Dec 2026)

**The adapter.**
- **Function:** a USB to CAN-FD adapter that lets a laptop join one robot CAN bus.
- **Hardware:**
  - STM32G474CEU6 running the mjbots fdcanusb firmware (gs_usb protocol, the same protocol ODrive's adapter uses);
  - an **ISO1042 isolated transceiver** powered by a **B0505S** isolated 5 V, the same parts as the robot's `can_nexus` transceiver boards;
  - 16 MHz crystal, 80 MHz CAN clock;
  - two JST GH 4-pin sockets with the **same S1 pinout as the drive's J3/J10**: 1 = 12 V (not passed through unless the adapter's R11 is fitted), 2 = CANH, 3 = CANL, 4 = the adapter's **isolated** CAN ground;
  - a 120 Ω termination slide switch, shipped **off**.
- **Status:** schematic done and pushed (origin/main 61cb4a7). 19 Dec: every open item re-checked against datasheets and source code, R9 changed to a 1210 (local commit). PCB and firmware not started.

**Decisions from the lead's review (17 Dec), and what each means for the drive:**

| Decision | Effect on the Nexus Drive |
| --- | --- |
| The robot's buses run **CAN-FD with BRS, 1 Mbit/s nominal / 2.5 Mbit/s data, 87.5 % sample point in both phases**, with the ODrive S1s on them. **87.5 % is now the team standard.** | The drive must move to this timing (U5) so it can join the robot's bus unchanged |
| The adapter is first for the **S1s through the ODrive GUI**; the Nexus Drives come later, through our own Python tools | Decide which CAN protocol the drive firmware speaks (U8) |
| The robot has **two buses** (left leg, right leg), node IDs 1-4 on each, and may later carry **7 drives per bus** | 7 drives don't fit at 2.5 Mbit/s data (about 100-120 % bus load); see U7 |
| The data rate may change later. Order of change: **the drives first**, then the robot's STM32, then the adapter | Keep the data-rate setting easy to change (U5) |
| Each bus gets an outside **service connector** for the adapter (proposed, waiting for the lead) | Fed from the last drive's J10; no board change (U6) |

## To do on the drive: hardware

- [x] **U1: Settled 19 Dec: no change to the drive.** ODrive's CAN guide confirms the rule: the S1's CAN GND pins connect only to each other, and "you must connect your CAN bus ground to DC- at the system star point." So the drive keeps **R65 unfitted** (README N50), and the tie to DC− is made **once per bus in the robot's harness**, at the star point. That is now a recommendation to the lead in the adapter README. Don't fit R65 on every drive; fitting it on exactly one drive per bus is only a fallback if the harness can't do it.
  - Background: if no point is ever tied, CAN_GND connects to nothing, and the isolated nodes (the adapter, the robot's `can_nexus` boards) float. It usually still works, but with less noise margin.
- [x] **U2: Done 18 Dec.** The crystal did have a footprint (3225) and an MPN (Abracon ABM8-16.000MHZ-9-D1G-T, CL 9 pF), but its load caps were 10 pF. Now Y1 = YXC X322516MLB4SI (as on the adapter) and C1/C3 = 12 pF CL10C120JB8NNNC. See the drive README. The original note follows. **The crystal has no part number or footprint.** In `hardware/stm32g474.kicad_sch` the crystal symbol is `Crystal_GND24_Small` with an empty Footprint field and no MPN. The adapter uses **YXC X322516MLB4SI** (16 MHz, 3225, 9 pF load, JLC basic part C13738) with 12 pF load caps; using the same part keeps the BOM simple. Check the drive's 10 pF load caps (C1/C2 `CL10C100JB8NNNC`) against the chosen crystal: C ≈ 2 × (CL − ~3 pF stray).
- [x] **U3: Settled 19 Dec: keep the NUP2105L.** No clamp TVS can both survive a steady 48 V short and still protect the transceivers (TCAN1042GV ±58 V, ISO1042 ±70 V bus-fault rating). To survive 48 V it needs a standoff of at least 48 V, and such a TVS clamps at roughly 75-80 V under surge current, above those ratings. A steady 48 V short alone is within the transceivers' fault rating; only the 24 V TVS would suffer. So the TVS stays as ESD and transient protection, and 48 V shorts are prevented in the harness (routing, strain relief, keyed connectors). The adapter uses the same part, so both ends match.

- [ ] **U9 (found 19 Dec in the adapter's schematic review): SW1, the CAN termination switch, has no part number, and its footprint has no real part behind it.** The footprint `SW_DIP_SPSTx01_Slide_6.7x4.1mm_W8.61mm_P2.54mm_LowProfile` is drawn from the CTS 219 series, but CTS makes the 219 only from 2 positions up (CTS 219 datasheet, ordering table). The adapter now uses **Nidec Copal CHS-01TB** (1 position, gull wing, 6 V / 100 mA, LCSC C2680613) with KiCad's `SW_DIP_SPSTx01_Slide_Copal_CHS-01B_W7.62mm_P1.27mm` footprint. Use the same on the drive: change SW1's footprint and add MPN `CHS-01TB`. The PCB then needs the new footprint placed. Also worth checking the drive's other parts for missing MPNs at the same time.

## To do on the drive: firmware (`firmware/nexus_drive.ioc` and init code)

- [x] **U4: Turn on transmitter delay compensation (TDC). Done 23 Dec** in `firmware/Core/Src/nexus_can.c` (firmware step 2): the offset sits in the same table as the bit timing, 28 tq for 2.5 Mbit/s and 14 tq for 5 Mbit/s, and is applied with `HAL_FDCAN_ConfigTxDelayCompensation()` + `HAL_FDCAN_EnableTxDelayCompensation()` before the node starts. Not yet checked on hardware. The original note follows.
  - CubeMX doesn't set it. Call `HAL_FDCAN_ConfigTxDelayCompensation(h, offset, 0)`, then `HAL_FDCAN_EnableTxDelayCompensation(h)`, before `HAL_FDCAN_Start()`.
  - Put the offset at the data sample point, not just past the transceiver delay:
    - 2.5 Mbit/s at 87.5 %: **28 tq** (350 ns), the robot's value (stm32_zeuss `act_odrive.c`, `ODRV_TDC_OFFSET`);
    - 5 Mbit/s (16 tq) at 87.5 %: 14 tq.
  - The robot's first 5 Mbit/s attempt failed because the offset (20 tq = 250 ns) was past the end of the 200 ns bit.
- [x] **U5: Move the FDCAN timing to the team standard: 87.5 % in both phases.** Done 20 Dec: the .ioc has nominal 69/10/10 and data 2.5 Mbit/s 27/4/4. 23 Dec: the firmware now holds the timing in one table in `nexus_can.c` (the .ioc values are overwritten at start-up), with the 5 Mbit/s row ready and a `NexusCan_SetDataRate()` call to switch at runtime.
  - Values at the 80 MHz FDCAN clock, copied from the robot (stm32_zeuss `main.c`); the 5 Mbit/s row is calculated the same way:

    | Phase | Prescaler | Seg1 | Seg2 | SJW | tq/bit | Sample point |
    | --- | --- | --- | --- | --- | --- | --- |
    | Nominal, 1 Mbit/s | 1 | 69 | 10 | 10 | 80 | 87.5 % |
    | Data, 2.5 Mbit/s (**default, the robot today**) | 1 | 27 | 4 | 4 | 32 | 87.5 % |
    | Data, 5 Mbit/s (if 7 drives per bus, U7) | 1 | 13 | 2 | 2 | 16 | 87.5 % |

  - The drive's .ioc today has nominal 80 % (Seg1 63 / Seg2 16) and data 5 Mbit/s at 75 % (Seg1 11 / Seg2 4). Change it to the table.
  - Keep the data timing in one place (one table or a stored setting), because the rate may change later. Changing it is one entry per rate, not a CubeMX rerun.
  - At 80 MHz and 87.5 %, these data rates come out exact: 1, 1.25, 2, 2.5, 5 Mbit/s. ODrive needs a rate that divides 10 MHz, which all of these do.

## Decisions to make on the drive

- [ ] **U6: Service connector (proposed to the lead, not approved yet).**
  - The proposal: drive to drive stays GH. One short harness cable runs from the **free J10 (CAN OUT) of the last drive** on each bus to a locking socket on the robot's shell, and the adapter plugs in there.
  - **No change to the drive board.**
  - The last drive keeps **SW1 (termination) ON**, because it is still the physical end of the bus; the adapter's switch stays off.
  - Keep that cable short (a few tens of cm): at 2.5-5 Mbit/s it is a stub.
  - If the lead picks something else, update this item.
- [ ] **U7: 7 drives per bus (a robot decision; the drive is ready either way).** At about 2200 frames/s per drive, 7 drives make about 15,400 frames/s per bus. Corrected 19 Dec from my own frame-time calculation, which matches the robot's measured 58 % at 4 drives:
  - at 2.5 Mbit/s data, about **100-120 % bus load: does not fit**;
  - at 5 Mbit/s, about **75-87 %: fits, but with little spare** for retries and the ODrive GUI's polling.

  **The S1 supports 5 Mbit/s data** (checked 19 Dec: S1 datasheet, CAN up to 8 Mbit/s; ODrive's `data_baud_rate` reference lists 5M; needs firmware 0.6.12+ and `tx_brs`). The drive's TCAN1042GV is rated for 5 Mbit/s. Options: all nodes move to 5 Mbit/s data (U4/U5 values ready), and/or the drive sends fewer frames, or packs several values into one 64-byte FD frame, for more margin.
- [ ] **U8: Which CAN protocol does the Nexus Drive firmware speak?** Narrowed 19 Dec: the ODrive GUI is **out either way**, because ODrive's GUI docs say boards "from vendors other than ODrive Robotics" are not supported. So the choice only affects the robot's STM32 code:
  - **ODrive's CANSimple** (`node_id << 5 | cmd_id`): the robot's existing S1 code could drive a Nexus Drive with few changes, and S1s and Nexus Drives could be swapped one at a time;
  - **our own protocol:** freedom to pack more data per frame (helps U7), but the robot firmware and our Python tools need a new driver.

  Decide before writing the drive's CAN layer. The node IDs must also fit the robot's scheme (1-4 per bus, or up to 7).

## What might change (watch these)

- **The data rate.** 2.5 Mbit/s is today's robot setting. 5 Mbit/s is likely if 7 drives per bus happens (U7). Above 5 Mbit/s would need faster transceivers: the drive's TCAN1042GV, the robot's ISO1042 and the adapter's ISO1042 all stop at 5 Mbit/s. That is a parts change on every board.
- **The adapter's MCU.** Decided 19 Dec to stay on the G474: a faster adapter chip wouldn't speed up Windows logging, which is limited on the PC side. The throughput test at bring-up confirms it. This doesn't affect the drive.
- **The service connector type** (U6), once the lead or the mech side decides.
- **The S1s leave the bus** as Nexus Drives replace them. After that, the 87.5 % timing and ODrive's rate rules are no longer forced by the S1s, but 87.5 % stays the team standard unless the lead changes it.
