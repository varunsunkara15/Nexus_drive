/*
 * nexus_pwm - TIM1 three-phase PWM and the hardware break path
 * (firmware step 7).
 *
 * TIM1 drives the DRV8353 in 6x PWM mode: CH1/CH1N = phase A high/low,
 * CH2/CH2N = B, CH3/CH3N = C, with the dead time inserted by the timer
 * (docs/power-stage.md). The centre-aligned counter runs at 20 kHz,
 * chosen in README item N10 from the December simulations: 20 kHz keeps
 * more margin against a false overvoltage trip at full battery than
 * 15 kHz and heats the damper resistor R61 less.
 *
 * The break input is `DRV_nFAULT` (PB12, TIM1_BKIN, active low), so a
 * driver fault stops the bridge in hardware with no software in the
 * path. Per README item N43 the timer is set up so that a break turns
 * **all three low sides on** (OISx = 0, OISxN = 1, OSSI set), which
 * brakes the motor instead of letting it coast. A break latches:
 * automatic output enable is off, so only the firmware can restart the
 * bridge, and only after the fault line has gone high again.
 *
 * Two things are needed for current to flow: MOE in the timer and the
 * DRV8353's own ENABLE pin (`GATE_EN`, PC4). This module owns both.
 *   - NexusPwm_Disable(): GATE_EN low and MOE off. The gate driver is
 *     off, the bridge is open, the motor coasts.
 *   - A break: MOE off by hardware, GATE_EN untouched, so the low sides
 *     stay driven and the motor brakes.
 */
#ifndef NEXUS_PWM_H
#define NEXUS_PWM_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32g4xx_hal.h"

/* 20 kHz (N10). TIM1 runs from the 160 MHz APB2 timer clock, and the
 * centre-aligned counter goes up and down once per PWM period, so the
 * reload value is 160 MHz / (2 x 20 kHz) = 4000 counts. One count is
 * 6.25 ns, so a duty cycle resolves to about 0.025 %. */
#define NEXUS_PWM_FREQ_HZ      20000u
#define NEXUS_PWM_TIMER_HZ     160000000u
#define NEXUS_PWM_PERIOD_TICKS (NEXUS_PWM_TIMER_HZ / (2u * NEXUS_PWM_FREQ_HZ))

/*
 * Dead time: both FETs of a leg are off for this long at every edge, so
 * they can never conduct at the same time.
 *
 * 500 ns is a deliberately safe starting value for bring-up - 1 % of the
 * 50 us period, which costs a little voltage and adds a little current
 * distortion, and nothing worse. It has to be measured on a scope with
 * the real gate drive and trimmed down (moteus-class drives run a few
 * hundred nanoseconds). Note the DRV8353 also inserts dead time of its
 * own, set over SPI in step 4b; the two add up, so measure before
 * trusting either number.
 */
#define NEXUS_PWM_DEAD_TIME_NS 500u

typedef enum {
    NEXUS_PWM_OFF = 0,     /* gate driver disabled, bridge open, motor coasts */
    NEXUS_PWM_LIVE,        /* outputs enabled, duty cycles applied */
    NEXUS_PWM_BREAK        /* break latched: low sides on, waiting for a reset */
} NexusPwmState;

/* Set up TIM1 and start the counter with the outputs off. Call after
 * MX_TIM1_Init(), which leaves CubeMX's edge-aligned 65535-count
 * configuration with no dead time behind. Returns false on a HAL error. */
bool NexusPwm_Init(TIM_HandleTypeDef *htim);

/* Enable the bridge: duty cycles go to zero (all low sides on, the zero
 * voltage vector), then the timer outputs, then the gate driver.
 * Refused while a break is latched. */
bool NexusPwm_Enable(void);

/* Gate driver off, then timer outputs off: the motor coasts. */
void NexusPwm_Disable(void);

/* Duty cycle per phase, 0.0 to 1.0, where 0.0 is the low side on for the
 * whole period. Values outside the range are clamped. Does nothing
 * unless the bridge is live. Safe to call from the control interrupt. */
void NexusPwm_SetDuty(float duty_a, float duty_b, float duty_c);

/* The same in timer counts, 0 to NEXUS_PWM_PERIOD_TICKS. */
void NexusPwm_SetDutyTicks(uint16_t ticks_a, uint16_t ticks_b, uint16_t ticks_c);

/* All three low sides on: the motor is shorted through the low-side
 * FETs and brakes. The gate driver stays enabled. */
void NexusPwm_Brake(void);

NexusPwmState NexusPwm_State(void);

/* The timer's master output enable: true while the pins are driving the
 * duty cycles rather than the break idle levels. Cleared by hardware on
 * a break, which is how the N43 test checks the hardware did the work. */
bool NexusPwm_OutputsEnabled(void);

uint32_t      NexusPwm_BreakCount(void);

/* True while the nFAULT line reads low (the backstop poll in
 * NexusPwm_Service, in case the break input itself is misconfigured). */
bool NexusPwm_FaultPinLow(void);

/* Clear a latched break. Refused while the fault line is still low.
 * The bridge stays off; NexusPwm_Enable() has to be called again. */
bool NexusPwm_ClearBreak(void);

/* Fire the break from software (BDTR's break generation bit). This is
 * how the N43 behaviour can be tested without a gate driver or a motor:
 * the outputs must jump to all-low-sides-on and the break must latch. */
void NexusPwm_TriggerBreak(void);

/* Call every main-loop pass: watches the fault pin as a backstop and
 * keeps the state in step with the hardware. */
void NexusPwm_Service(uint32_t now_ms);

/* What was actually programmed, for the console and the status frame. */
uint32_t NexusPwm_FrequencyHz(void);
uint16_t NexusPwm_DeadTimeNs(void);

#endif /* NEXUS_PWM_H */
