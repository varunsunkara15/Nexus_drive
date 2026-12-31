/*
 * nexus_pwm - TIM1 three-phase PWM and the hardware break path
 * (firmware step 7). See Core/Inc/nexus_pwm.h.
 */
#include "nexus_pwm.h"

#include "main.h"
#ifdef NEXUS_BOARD_NUCLEO
#include "nexus_board_nucleo.h"
#endif

/* ------------------------------------------------------------------ */
/* Module state                                                        */
/* ------------------------------------------------------------------ */

static TIM_HandleTypeDef   *nexus_pwm_htim;
static volatile NexusPwmState nexus_pwm_state;
static volatile uint32_t    nexus_pwm_break_count;
static uint16_t             nexus_pwm_dtg;      /* the DTG value programmed */

/* ------------------------------------------------------------------ */
/* Dead time                                                           */
/* ------------------------------------------------------------------ */
/*
 * BDTR's DTG field is not a plain number of clocks (RM0440, TIMx_BDTR).
 * With the dead-time clock equal to the timer clock (CKD = 1) one step
 * is 6.25 ns, and the ranges are:
 *
 *   0xxxxxxx : DTG[6:0] steps of 1  ->   0 ns .. 793.75 ns
 *   10xxxxxx : (64 + DTG[5:0]) x 2  -> 800 ns .. 1587.5 ns
 *   110xxxxx : (32 + DTG[4:0]) x 8  (coarser still)
 *   111xxxxx : (32 + DTG[4:0]) x 16
 *
 * Only the first two are needed here; anything longer than 1.5 us would
 * be a design problem, not a setting, so the value is clamped and the
 * result is reported back by NexusPwm_DeadTimeNs() for the console.
 */
#define NEXUS_PWM_TICKS_PER_US (NEXUS_PWM_TIMER_HZ / 1000000u) /* 160 */

static uint16_t nexus_pwm_dtg_from_ns(uint32_t ns)
{
    /* ns x 160 / 1000, written so it cannot overflow 32 bits. */
    uint32_t ticks = (ns * NEXUS_PWM_TICKS_PER_US) / 1000u;

    if (ticks <= 127u) {
        return (uint16_t)ticks;
    }
    if (ticks <= 254u) {
        /* Round to the nearest even number of ticks, then encode. */
        uint32_t half = ticks / 2u;
        if (half < 64u) {
            half = 64u;
        }
        return (uint16_t)(0x80u | (half - 64u));
    }
    return 0x80u | 0x3Fu; /* clamp: 1587.5 ns */
}

static uint32_t nexus_pwm_ns_from_dtg(uint16_t dtg)
{
    uint32_t ticks;

    if ((dtg & 0x80u) == 0u) {
        ticks = dtg & 0x7Fu;
    } else {
        ticks = (64u + (dtg & 0x3Fu)) * 2u;
    }
    return (ticks * 1000u) / NEXUS_PWM_TICKS_PER_US;
}

/* ------------------------------------------------------------------ */
/* The gate driver's enable pin                                        */
/* ------------------------------------------------------------------ */

static void nexus_pwm_gate_driver(bool enabled)
{
    HAL_GPIO_WritePin(GATE_EN_GPIO_Port, GATE_EN_Pin,
                      enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* ------------------------------------------------------------------ */
/* Set-up                                                              */
/* ------------------------------------------------------------------ */

bool NexusPwm_Init(TIM_HandleTypeDef *htim)
{
    TIM_OC_InitTypeDef oc = {0};
    TIM_BreakDeadTimeConfigTypeDef bdt = {0};
    const uint32_t channels[3] = { TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3 };

    if (htim == NULL) {
        return false;
    }

    nexus_pwm_htim        = htim;
    nexus_pwm_state       = NEXUS_PWM_OFF;
    nexus_pwm_break_count = 0u;

    /* Gate driver off before anything else moves. */
    nexus_pwm_gate_driver(false);

#ifdef NEXUS_BOARD_NUCLEO
    /* The 64-pin part has no PE10, so phase B's low side moves to PB0,
     * and PB12 gets an internal pull-up because the drive's 2 kOhm
     * pull-up on nFAULT is not there. */
    NexusNucleo_PreparePwm();
#endif

    /*
     * CubeMX leaves TIM1 edge-aligned, counting to 65535, with no dead
     * time. Overwrite that and re-run the HAL init, as the CAN module
     * does: the generated file stays untouched and can be regenerated.
     *
     * Centre-aligned counting (up then down) puts each phase's pulse in
     * the middle of the period. That is what a three-phase bridge wants:
     * the switching of the three legs is spread out instead of lining
     * up on one edge, which halves the current ripple, and the middle of
     * the period is where the phase current equals its average - which
     * is where step 6 will sample it.
     */
    htim->Init.Prescaler         = 0u;
    htim->Init.CounterMode       = TIM_COUNTERMODE_CENTERALIGNED1;
    htim->Init.Period            = NEXUS_PWM_PERIOD_TICKS;
    htim->Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    /* 0 = an update event at each end of the period, twice per PWM
     * period. Step 6 sets this to 1 once it knows which end it wants to
     * trigger the ADC from. */
    htim->Init.RepetitionCounter = 0u;
    htim->Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(htim) != HAL_OK) {
        return false;
    }

    oc.OCMode      = TIM_OCMODE_PWM1;
    oc.Pulse       = 0u;
    oc.OCPolarity  = TIM_OCPOLARITY_HIGH;
    oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
    oc.OCFastMode  = TIM_OCFAST_DISABLE;
    /* N43: on a break the high side goes off and the low side goes on,
     * so the motor is shorted through the low-side FETs and brakes. */
    oc.OCIdleState  = TIM_OCIDLESTATE_RESET; /* OISx  = 0 */
    oc.OCNIdleState = TIM_OCNIDLESTATE_SET;  /* OISxN = 1 */
    for (uint8_t i = 0u; i < 3u; i++) {
        if (HAL_TIM_PWM_ConfigChannel(htim, &oc, channels[i]) != HAL_OK) {
            return false;
        }
    }

    nexus_pwm_dtg = nexus_pwm_dtg_from_ns(NEXUS_PWM_DEAD_TIME_NS);

    /* OSSR: a channel that is switched off drives its inactive level
     * instead of floating, so a DRV8353 input is never left undriven.
     * OSSI: with the outputs disabled (MOE = 0) the pins keep driving
     * the idle levels above - this is what makes N43 work. */
    bdt.OffStateRunMode  = TIM_OSSR_ENABLE;
    bdt.OffStateIDLEMode = TIM_OSSI_ENABLE;
    /* Lock nothing yet. Before the first motor spin this should become
     * level 1, which freezes the dead time, the break and the idle
     * levels until the next reset so no later code can undo them. It is
     * left off while the values are still being measured. */
    bdt.LockLevel        = TIM_LOCKLEVEL_OFF;
    bdt.DeadTime         = nexus_pwm_dtg;
    bdt.BreakState       = TIM_BREAK_ENABLE;
    bdt.BreakPolarity    = TIM_BREAKPOLARITY_LOW; /* nFAULT is active low */
    /* About 50 ns of glitch rejection on the fault line: long enough to
     * ignore switching noise coupled onto a 2 kOhm pull-up, far shorter
     * than any real fault the DRV8353 reports. */
    bdt.BreakFilter      = 3u;
    bdt.BreakAFMode      = TIM_BREAK_AFMODE_INPUT;
    bdt.Break2State      = TIM_BREAK2_DISABLE;
    bdt.Break2Polarity   = TIM_BREAK2POLARITY_HIGH;
    bdt.Break2Filter     = 0u;
    bdt.Break2AFMode     = TIM_BREAK_AFMODE_INPUT;
    /* No automatic re-enable: a break latches until the firmware clears
     * it, so a fault cannot be papered over by the next period. */
    bdt.AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE;
    if (HAL_TIMEx_ConfigBreakDeadTime(htim, &bdt) != HAL_OK) {
        return false;
    }
    /* The BKIN pin itself was enabled as a break source by CubeMX, in
     * TIM1_AF1 (BKINE/BKINP). Nothing above touches that register, so
     * that part of the generated configuration still stands. */

    /* Start the counter and all six outputs, then take the master output
     * enable away again: the timer runs, the pins are driven to the idle
     * levels, and nothing can reach the motor while GATE_EN is low. */
    for (uint8_t i = 0u; i < 3u; i++) {
        if (HAL_TIM_PWM_Start(htim, channels[i]) != HAL_OK) {
            return false;
        }
        if (HAL_TIMEx_PWMN_Start(htim, channels[i]) != HAL_OK) {
            return false;
        }
    }
    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(htim);

    /* The break interrupt only records what the hardware has already
     * done; it is not in the path that stops the bridge. Highest
     * priority all the same, so the fault state is never stale. */
    __HAL_TIM_CLEAR_FLAG(htim, TIM_FLAG_BREAK);
    __HAL_TIM_ENABLE_IT(htim, TIM_IT_BREAK);
    HAL_NVIC_SetPriority(TIM1_BRK_TIM15_IRQn, 0u, 0u);
    HAL_NVIC_EnableIRQ(TIM1_BRK_TIM15_IRQn);

    return true;
}

/* ------------------------------------------------------------------ */
/* Running                                                             */
/* ------------------------------------------------------------------ */

bool NexusPwm_Enable(void)
{
    if ((nexus_pwm_htim == NULL) || (nexus_pwm_state == NEXUS_PWM_BREAK)) {
        return false;
    }
    if (NexusPwm_FaultPinLow()) {
        return false;
    }

    NexusPwm_SetDutyTicks(0u, 0u, 0u);
    __HAL_TIM_MOE_ENABLE(nexus_pwm_htim);
    nexus_pwm_gate_driver(true);
    nexus_pwm_state = NEXUS_PWM_LIVE;
    return true;
}

void NexusPwm_Disable(void)
{
    if (nexus_pwm_htim == NULL) {
        return;
    }
    nexus_pwm_gate_driver(false);
    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(nexus_pwm_htim);
    NexusPwm_SetDutyTicks(0u, 0u, 0u);
    if (nexus_pwm_state != NEXUS_PWM_BREAK) {
        nexus_pwm_state = NEXUS_PWM_OFF;
    }
}

void NexusPwm_SetDutyTicks(uint16_t ticks_a, uint16_t ticks_b, uint16_t ticks_c)
{
    TIM_TypeDef *tim;

    if (nexus_pwm_htim == NULL) {
        return;
    }
    tim = nexus_pwm_htim->Instance;

    if (ticks_a > NEXUS_PWM_PERIOD_TICKS) { ticks_a = NEXUS_PWM_PERIOD_TICKS; }
    if (ticks_b > NEXUS_PWM_PERIOD_TICKS) { ticks_b = NEXUS_PWM_PERIOD_TICKS; }
    if (ticks_c > NEXUS_PWM_PERIOD_TICKS) { ticks_c = NEXUS_PWM_PERIOD_TICKS; }

    /* The compare registers are preloaded, so all three take effect at
     * the same update event: the three phases never change a period
     * apart from each other. */
    tim->CCR1 = ticks_a;
    tim->CCR2 = ticks_b;
    tim->CCR3 = ticks_c;
}

void NexusPwm_SetDuty(float duty_a, float duty_b, float duty_c)
{
    const float scale = (float)NEXUS_PWM_PERIOD_TICKS;
    float d[3] = { duty_a, duty_b, duty_c };
    uint16_t ticks[3];

    for (uint8_t i = 0u; i < 3u; i++) {
        if (!(d[i] > 0.0f)) {   /* also catches NaN */
            ticks[i] = 0u;
        } else if (d[i] >= 1.0f) {
            ticks[i] = (uint16_t)NEXUS_PWM_PERIOD_TICKS;
        } else {
            ticks[i] = (uint16_t)((d[i] * scale) + 0.5f);
        }
    }
    NexusPwm_SetDutyTicks(ticks[0], ticks[1], ticks[2]);
}

void NexusPwm_Brake(void)
{
    /* Duty zero in PWM mode 1 means the high side never turns on and the
     * low side is on for the whole period. */
    NexusPwm_SetDutyTicks(0u, 0u, 0u);
}

/* ------------------------------------------------------------------ */
/* Break                                                               */
/* ------------------------------------------------------------------ */

void HAL_TIMEx_BreakCallback(TIM_HandleTypeDef *htim)
{
    if (htim != nexus_pwm_htim) {
        return;
    }
    nexus_pwm_break_count++;
    nexus_pwm_state = NEXUS_PWM_BREAK;
}

/*
 * TIM1 break (and TIM15) interrupt. As with FDCAN1, CubeMX was not asked
 * for this NVIC entry, so stm32g4xx_it.c has no handler and the weak
 * default in the startup file is overridden here. Tick the box in
 * nexus_drive.ioc and this function has to go, or the link will fail.
 */
void TIM1_BRK_TIM15_IRQHandler(void)
{
    HAL_TIM_IRQHandler(nexus_pwm_htim);
}

bool NexusPwm_FaultPinLow(void)
{
    /* PB12 is an alternate-function pin, but the input register still
     * shows its level, so the fault line can be read directly. */
    return HAL_GPIO_ReadPin(DRV_nFAULT_GPIO_Port, DRV_nFAULT_Pin) == GPIO_PIN_RESET;
}

bool NexusPwm_ClearBreak(void)
{
    if ((nexus_pwm_htim == NULL) || (nexus_pwm_state != NEXUS_PWM_BREAK)) {
        return false;
    }
    if (NexusPwm_FaultPinLow()) {
        return false; /* the driver is still reporting a fault */
    }

    nexus_pwm_gate_driver(false);
    NexusPwm_SetDutyTicks(0u, 0u, 0u);
    __HAL_TIM_CLEAR_FLAG(nexus_pwm_htim, TIM_FLAG_BREAK);
    nexus_pwm_state = NEXUS_PWM_OFF;
    return true;
}

void NexusPwm_TriggerBreak(void)
{
    if (nexus_pwm_htim == NULL) {
        return;
    }
    /* BG in the event generation register: exactly the break event the
     * nFAULT pin would cause, so the N43 behaviour and the latch can be
     * tested with no gate driver and no motor. */
    SET_BIT(nexus_pwm_htim->Instance->EGR, TIM_EGR_BG);
}

void NexusPwm_Service(uint32_t now_ms)
{
    (void)now_ms;

    if (nexus_pwm_htim == NULL) {
        return;
    }

    /*
     * Backstop. The break input stops the bridge in hardware, which is
     * what protects the FETs - but the BKIN polarity pair (BKINP in AF1
     * and BKP in BDTR) is easy to get backwards, and that mistake would
     * be silent until the first real fault. So the fault line is also
     * read here: if it is low and the hardware did not react, the
     * firmware shuts the bridge down itself.
     */
    if (NexusPwm_FaultPinLow() && (nexus_pwm_state == NEXUS_PWM_LIVE)) {
        NexusPwm_Disable();
        nexus_pwm_break_count++;
        nexus_pwm_state = NEXUS_PWM_BREAK;
    }
}

/* ------------------------------------------------------------------ */
/* Reporting                                                           */
/* ------------------------------------------------------------------ */

NexusPwmState NexusPwm_State(void)      { return nexus_pwm_state; }

bool NexusPwm_OutputsEnabled(void)
{
    if (nexus_pwm_htim == NULL) {
        return false;
    }
    return READ_BIT(nexus_pwm_htim->Instance->BDTR, TIM_BDTR_MOE) != 0u;
}

uint32_t      NexusPwm_BreakCount(void) { return nexus_pwm_break_count; }
uint32_t      NexusPwm_FrequencyHz(void)
{
    return NEXUS_PWM_TIMER_HZ / (2u * NEXUS_PWM_PERIOD_TICKS);
}
uint16_t NexusPwm_DeadTimeNs(void)
{
    return (uint16_t)nexus_pwm_ns_from_dtg(nexus_pwm_dtg);
}
