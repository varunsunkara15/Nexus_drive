# Third-party notices

## mjbots moteus

Parts of this design are derived from the **moteus-x1** motor controller by mjbots Robotic Systems:
https://github.com/mjbots/moteus (hardware in `hw/x1`, commit `8f747f4`).

moteus is licensed under the Apache License, Version 2.0. A copy is in [LICENSES/moteus-Apache-2.0.txt](LICENSES/moteus-Apache-2.0.txt).

| File in this repo | Source in moteus | Changes |
| --- | --- | --- |
| `hardware/h_bridge.kicad_sch` | `hw/x1/h_bridge.kicad_sch` | Retargeted sheet instances to this project, changed title block |
| `hardware/gate_driver.kicad_sch` | `hw/x1/gate_driver.kicad_sch` | Retargeted sheet instances to this project, changed title block; split the `MOTOR_HIZ` label into `INLA`/`INLB`/`INLC` for 6-PWM mode |
| `hardware/current_sense.kicad_sch` | `hw/x1/current_sense.kicad_sch` | Retargeted sheet instances to this project, changed title block |
| `hardware/bulk_capacitance.kicad_sch` | `hw/x1/bulk_capacitance.kicad_sch` (commit `44b4cc0`) | Retargeted sheet instances to this project, changed title block, renumbered C45–C80 to C39–C74, moved onto the 50-mil grid |
| `hardware/power_input.kicad_sch` | `hw/x1/power_input.kicad_sch` (commit `44b4cc0`) | Retargeted instances, hierarchical labels made global, XT30 replaced by XT60, removed mounting holes, screw pads and the GND/GNDPWR net tie, renumbered, snapped to the 50-mil grid, added no-connect flags and 2 × 100 µF bulk capacitors |
| `hardware/lib/moteus.pretty/` (`21-0664E_1233-1C_MXM`, `SOT-5x3_DRL0008A_TEX`, `IND_DFE252012_MUR`, `IND_6028-WE-LQS_WRE`) and `hardware/lib/moteus.kicad_sym` (`MAX17760ATC+`, `TPS629203DRLR`, `74404042470`) | `hw/x1/moteus.pretty/`, symbols from `hw/x1/power_input.kicad_sch` | Footprints unmodified; symbol pin types corrected (TPS629203 GND/SW, MAX17760 VCC, inductor pins passive) |
| `hardware/lib/moteus.pretty/*.kicad_mod` | `hw/x1/moteus.pretty/` | Unmodified copies of `NetTie-2_SMD_Pad0.2`, `POWER_M2.5`, `SOD-523_STM`, `RTA0040B` |
| `hardware/lib/moteus.kicad_sym` | `BAT41KFILM` and `DRV8353SRTAR` symbols from the sheets above | Extracted into a standalone library |
| `hardware/nexus_drive.kicad_pro` | Net classes `Default`, `Gate`, `Current Sense`, `HV` from `hw/x1/moteus_x1.kicad_pro` | Net-class patterns rewritten for this project's net names |
