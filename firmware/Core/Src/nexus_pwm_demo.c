#include "nexus_pwm_demo.h"

#include "main.h"
#include "nexus_fault.h"
#include "nexus_pwm.h"

#ifndef NEXUS_BOARD_NUCLEO
#warning "The PWM demo is built for the drive board. It enables the gate driver: disconnect the motor."
#endif

/*
 * One cycle of the sequence, in milliseconds from its start:
 *
 *   0 .. 2000   bridge off. The pins show the break idle levels, so a
 *               scope sees the low sides high and the high sides low
 *               even now. GATE_EN is low, so nothing reaches a motor.
 *   2000.. 7000 live, duty 25 % / 50 % / 75 %. This is the measurement
 *               window: period 50 us, the three pulses centred in the
 *               period, and about 500 ns where both FETs of a leg are
 *               off at every edge.
 *   7000..12000 live, a 2 Hz three-phase sine, 10 % to 90 % duty. Proves
 *               the duty maths and that all three legs move together.
 *   12000       software break. The outputs must jump to all-low-sides
 *               -on, the master output enable must clear by itself, and
 *               the supervisor must latch a gate-driver fault. All three
 *               are checked; a failure is remembered.
 *   12500       the fault is cleared through the supervisor and the
 *               cycle starts again.
 *
 * While the bridge is live the status LED shows the running pattern, and
 * between the break and the clear it blinks fault 1 (gate driver), so
 * the whole sequence can be followed on the LED alone.
 */
#define DEMO_OFF_MS    2000u
#define DEMO_FIXED_MS  7000u
#define DEMO_SINE_MS   12000u
#define DEMO_BREAK_MS  12500u
#define DEMO_CYCLE_MS  13000u

/* The sine step period: 24 steps per electrical turn at 2 Hz. */
#define DEMO_SINE_STEP_MS (1000u / (2u * 24u))

static const float demo_sine[24] = {
    0.50000f, 0.60353f, 0.70000f, 0.78284f, 0.84641f, 0.88637f,
    0.90000f, 0.88637f, 0.84641f, 0.78284f, 0.70000f, 0.60353f,
    0.50000f, 0.39647f, 0.30000f, 0.21716f, 0.15359f, 0.11363f,
    0.10000f, 0.11363f, 0.15359f, 0.21716f, 0.30000f, 0.39647f
};

static uint32_t demo_cycle_start_ms;
static uint32_t demo_sine_step_ms;
static uint8_t  demo_sine_index;
static uint8_t  demo_phase;          /* which part of the sequence is running */
static uint32_t demo_break_tests;
static uint32_t demo_break_failures;

void NexusPwmDemo_Init(uint32_t now_ms)
{
    demo_cycle_start_ms = now_ms;
    demo_sine_step_ms   = now_ms;
    demo_sine_index     = 0u;
    demo_phase          = 0u;
    demo_break_tests    = 0u;
    demo_break_failures = 0u;
    NexusFault_RequestStop();
}

static void demo_check_break(void)
{
    /* Three things have to be true: the hardware cleared the master
     * output enable by itself, the PWM module saw the break, and the
     * supervisor turned that into a latched gate-driver fault. That is
     * the whole chain from the timer to the status LED. */
    bool outputs_off = !NexusPwm_OutputsEnabled();
    bool pwm_latched = (NexusPwm_State() == NEXUS_PWM_BREAK);
    bool supervised  = (NexusFault_State() == NEXUS_DRIVE_FAULT) &&
                       ((NexusFault_Latched() &
                         NEXUS_FAULT_BIT(NEXUS_FAULT_GATE_DRIVER)) != 0u);

    demo_break_tests++;
    if (!outputs_off || !pwm_latched || !supervised) {
        demo_break_failures++;
    }
}

void NexusPwmDemo_Update(uint32_t now_ms)
{
    uint32_t t = now_ms - demo_cycle_start_ms;

    if (t >= DEMO_CYCLE_MS) {
        demo_cycle_start_ms = now_ms;
        demo_phase = 0u;
        t = 0u;
    }

    if (t < DEMO_OFF_MS) {
        if (demo_phase == 0u) {
            NexusFault_RequestStop();
            demo_phase = 1u;
        }
        return;
    }

    if (t < DEMO_FIXED_MS) {
        if (demo_phase == 1u) {
            /* Through the supervisor, not straight at the timer: the
             * state machine is the only thing allowed to put the bridge
             * live, and it refuses if anything is wrong. */
            if (NexusFault_RequestRun()) {
                NexusPwm_SetDuty(0.25f, 0.50f, 0.75f);
            }
            demo_phase = 2u;
        }
        return;
    }

    if (t < DEMO_SINE_MS) {
        if (demo_phase == 2u) {
            demo_sine_index   = 0u;
            demo_sine_step_ms = now_ms;
            demo_phase        = 3u;
        }
        if ((now_ms - demo_sine_step_ms) >= DEMO_SINE_STEP_MS) {
            demo_sine_step_ms = now_ms;
            demo_sine_index   = (uint8_t)((demo_sine_index + 1u) % 24u);
            NexusPwm_SetDuty(demo_sine[demo_sine_index],
                             demo_sine[(demo_sine_index + 8u) % 24u],
                             demo_sine[(demo_sine_index + 16u) % 24u]);
        }
        return;
    }

    if (t < DEMO_BREAK_MS) {
        if (demo_phase == 3u) {
            NexusPwm_TriggerBreak();
            demo_phase = 4u;
        } else if (demo_phase == 4u) {
            /* One pass later, so the interrupt has certainly run. */
            demo_check_break();
            demo_phase = 5u;
        }
        return;
    }

    if (demo_phase == 5u) {
        /* Clearing goes through the supervisor as well, which releases
         * the timer's break latch and then its own. It refuses while
         * the fault line is still low - another thing worth proving. */
        if (!NexusFault_Clear()) {
            demo_break_failures++;
        }
        demo_phase = 6u;
    }
}

bool NexusPwmDemo_Healthy(void)
{
    return demo_break_failures == 0u;
}

uint32_t NexusPwmDemo_BreakTests(void)    { return demo_break_tests; }
uint32_t NexusPwmDemo_BreakFailures(void) { return demo_break_failures; }
