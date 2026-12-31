/*
 * nexus_status_led - the RGB status LED D9.
 *
 * The state and the fault come from the supervisor (nexus_fault.h), so
 * there is only one source of truth about what the drive is doing.
 *
 *   blue, steady        idle
 *   blue, fast blink    calibrating
 *   cyan, steady        ready
 *   green, short flash  running
 *   red, counted blinks faulted: count the flashes, that is the fault
 *                       number in NexusFault (1 = gate driver, 2 =
 *                       overvoltage, ... 10 = internal)
 */
#ifndef NEXUS_STATUS_LED_H
#define NEXUS_STATUS_LED_H

#include <stdbool.h>
#include <stdint.h>

#include "nexus_fault.h"

/* Call periodically after MX_GPIO_Init(). */
void NexusStatusLed_Update(uint32_t now_ms);

/* Shared with the NUCLEO's single LED: is the lamp on at this instant
 * for a pattern of `code` flashes followed by a pause? */
bool NexusStatusLed_CodePattern(uint8_t code, uint32_t now_ms);

/* For Error_Handler, where interrupts are off and SysTick has stopped:
 * blinks the internal-fault code from a busy loop and never returns. */
void NexusStatusLed_Panic(void);

#endif /* NEXUS_STATUS_LED_H */
