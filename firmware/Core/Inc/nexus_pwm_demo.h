/*
 * nexus_pwm_demo - bring-up sequence for firmware step 7.
 *
 * Built only when the CMake option NEXUS_PWM_DEMO is on (the default on
 * a NUCLEO, off for the drive). It runs a fixed sequence so that the
 * PWM can be checked on a scope and the break behaviour (README item
 * N43) can be proved without a gate driver, a motor or a debugger.
 *
 * **It enables the gate driver.** On a drive board, never run it with a
 * motor connected.
 *
 * Scaffolding: step 9 replaces it with the real control loop.
 */
#ifndef NEXUS_PWM_DEMO_H
#define NEXUS_PWM_DEMO_H

#include <stdbool.h>
#include <stdint.h>

void NexusPwmDemo_Init(uint32_t now_ms);
void NexusPwmDemo_Update(uint32_t now_ms);

/* False if a break test did not do what N43 requires. */
bool NexusPwmDemo_Healthy(void);

/* How many break tests have run, and how many behaved. */
uint32_t NexusPwmDemo_BreakTests(void);
uint32_t NexusPwmDemo_BreakFailures(void);

#endif /* NEXUS_PWM_DEMO_H */
