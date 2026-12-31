#ifndef NEXUS_BOARD_NUCLEO_H
#define NEXUS_BOARD_NUCLEO_H

#include <stdint.h>

/* NUCLEO-G474RE test build only (CMake preset "Nucleo"). */
void NexusNucleo_Init(void);

/* LD2 (PA5) stands in for the drive's RGB LED, which is not wired on a
 * NUCLEO. It shows the same thing in one colour: 1 Hz = idle, fast
 * blink = calibrating, short flashes = ready or running, and in a fault
 * the fault number blinked out, exactly as the red LED does. */
void NexusNucleo_Update(uint32_t now_ms);

/* Called by NexusPwm_Init() on a NUCLEO: moves phase B's low side from
 * PE10 (absent on the 64-pin part) to PB0, and pulls PB12 up, because
 * the drive's 2 kOhm pull-up on nFAULT is not on this board. */
void NexusNucleo_PreparePwm(void);

#endif
