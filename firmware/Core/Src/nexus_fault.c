/*
 * nexus_fault - state machine, fault registry and safety limits
 * (firmware step 8). See Core/Inc/nexus_fault.h.
 */
#include "nexus_fault.h"

#include "main.h"
#include "nexus_can.h"
#include "nexus_pwm.h"

/* ------------------------------------------------------------------ */
/* What each fault does to the bridge                                  */
/* ------------------------------------------------------------------ */
/*
 * Two ways to stop, and the difference matters:
 *
 *   BRAKE - the three low-side FETs stay on, shorting the motor. The
 *           rotor meets resistance and stops; energy goes into the
 *           motor instead of back into the bus.
 *   COAST - the gate driver is switched off and the bridge opens. The
 *           rotor is free. For a leg carrying weight, that means it
 *           gives way.
 *
 * Which is right depends on the fault, and these choices should be put
 * to the lead before the drive carries anything:
 */
typedef enum { FAULT_ACTION_BRAKE = 0, FAULT_ACTION_COAST, FAULT_ACTION_LEAVE } FaultAction;

typedef struct {
    const char *name;
    FaultAction action;
} FaultInfo;

static const FaultInfo fault_info[NEXUS_FAULT_COUNT] = {
    [NEXUS_FAULT_NONE]           = { "none",          FAULT_ACTION_LEAVE },
    /* The hardware has already braked through the timer's idle levels
     * (N43). Touching GATE_EN now would release that brake. */
    [NEXUS_FAULT_GATE_DRIVER]    = { "gate driver",   FAULT_ACTION_LEAVE },
    /* Braking keeps the energy in the motor instead of pushing it into
     * a bus that is already too high. */
    [NEXUS_FAULT_OVERVOLTAGE]    = { "overvoltage",   FAULT_ACTION_BRAKE },
    /* The rails are collapsing; the gate drive cannot be trusted to
     * hold six FETs in a known state, so open the bridge. */
    [NEXUS_FAULT_UNDERVOLTAGE]   = { "undervoltage",  FAULT_ACTION_COAST },
    /* Something is drawing more than it should - possibly a short.
     * Shorting the windings on top of that is not the answer. */
    [NEXUS_FAULT_OVERCURRENT]    = { "overcurrent",   FAULT_ACTION_COAST },
    /* Braking dissipates in the same FETs that are already too hot. */
    [NEXUS_FAULT_OVERTEMP_FET]   = { "FET over-temperature",   FAULT_ACTION_COAST },
    [NEXUS_FAULT_OVERTEMP_MOTOR] = { "motor over-temperature", FAULT_ACTION_COAST },
    /* Position is unknown, so the motor must not be driven; braking at
     * least stops it moving on its own. */
    [NEXUS_FAULT_ENCODER]        = { "encoder",       FAULT_ACTION_BRAKE },
    /* Nobody is steering any more. Braking makes the joint stiff and
     * still rather than limp. */
    [NEXUS_FAULT_CAN_TIMEOUT]    = { "CAN timeout",   FAULT_ACTION_BRAKE },
    [NEXUS_FAULT_SELF_TEST]      = { "self-test",     FAULT_ACTION_COAST },
    [NEXUS_FAULT_INTERNAL]       = { "internal",      FAULT_ACTION_COAST },
};

/* ------------------------------------------------------------------ */
/* State                                                               */
/* ------------------------------------------------------------------ */

static volatile NexusDriveState fault_state;
static volatile uint32_t  fault_latched;      /* bitmask */
static volatile NexusFault fault_first;
static volatile uint32_t  fault_count;

static float    fault_bus_volts;
static bool     fault_bus_valid;
static bool     fault_encoder_ok = true;
static uint32_t fault_last_command_ms;
static bool     fault_command_seen;

/* ------------------------------------------------------------------ */
/* Raising and clearing                                                */
/* ------------------------------------------------------------------ */

static void fault_apply_action(NexusFault fault)
{
    switch (fault_info[fault].action) {
    case FAULT_ACTION_BRAKE:
        /* Duty to zero with the outputs still enabled: all three low
         * sides on. */
        NexusPwm_Brake();
        break;
    case FAULT_ACTION_COAST:
        NexusPwm_Disable();
        break;
    case FAULT_ACTION_LEAVE:
    default:
        break;
    }
}

void NexusFault_Raise(NexusFault fault)
{
    uint32_t primask;
    bool     already;

    if ((fault <= NEXUS_FAULT_NONE) || (fault >= NEXUS_FAULT_COUNT)) {
        return;
    }

    /* Faults can be raised from the main loop and from an interrupt, and
     * latching one is a read-modify-write, so it happens with interrupts
     * held off: otherwise two faults in the same instant could lose one
     * of them, which is exactly the case worth not losing. */
    primask = __get_PRIMASK();
    __disable_irq();
    already = (fault_latched & NEXUS_FAULT_BIT(fault)) != 0u;
    if (!already) {
        fault_count++;
        if (fault_first == NEXUS_FAULT_NONE) {
            fault_first = fault;
        }
        fault_latched |= NEXUS_FAULT_BIT(fault);
        fault_state = NEXUS_DRIVE_FAULT;
    }
    __set_PRIMASK(primask);

    if (already) {
        return; /* nothing new to say, and the action already happened */
    }

    fault_apply_action(fault);
}

/*
 * Is anything still wrong right now, as opposed to latched from before?
 *
 * The timer's own break latch is deliberately NOT counted here. It is
 * cleared as a separate step, because it is a latch and not a condition:
 * if it were treated as a condition, a break could never be cleared -
 * clearing it would be refused because it was still set.
 */
static bool fault_condition_present(void)
{
    if (NexusPwm_FaultPinLow()) {
        return true;
    }
    if (fault_bus_valid &&
        ((fault_bus_volts >= NEXUS_BUS_OVERVOLTAGE_V) ||
         (fault_bus_volts <= NEXUS_BUS_UNDERVOLTAGE_V))) {
        return true;
    }
    if (!fault_encoder_ok) {
        return true;
    }
    return false;
}

bool NexusFault_Clear(void)
{
    if (fault_state != NEXUS_DRIVE_FAULT) {
        return false;
    }
    /* Whatever caused it must be over first. */
    if (fault_condition_present()) {
        return false;
    }

    /* Then the timer's break latch, which is not ours to forget: it
     * refuses in its turn while the fault line is still low. */
    if (NexusPwm_State() == NEXUS_PWM_BREAK) {
        if (!NexusPwm_ClearBreak()) {
            return false;
        }
    }

    NexusPwm_Disable();
    fault_latched = 0u;
    fault_first   = NEXUS_FAULT_NONE;
    fault_state   = NEXUS_DRIVE_IDLE;
    return true;
}

/* ------------------------------------------------------------------ */
/* Set-up and housekeeping                                             */
/* ------------------------------------------------------------------ */

void NexusFault_Init(uint32_t now_ms)
{
    fault_state           = NEXUS_DRIVE_IDLE;
    fault_latched         = 0u;
    fault_first           = NEXUS_FAULT_NONE;
    fault_count           = 0u;
    fault_bus_volts       = 0.0f;
    fault_bus_valid       = false;
    fault_encoder_ok      = true;
    fault_last_command_ms = now_ms;
    fault_command_seen    = false;
}

void NexusFault_Service(uint32_t now_ms)
{
    /* The gate driver, through the timer's break latch. This catches
     * both a real DRV8353 fault and the software break used for
     * testing, and it is the one fault source that already exists in
     * hardware today. */
    if ((NexusPwm_State() == NEXUS_PWM_BREAK) &&
        ((fault_latched & NEXUS_FAULT_BIT(NEXUS_FAULT_GATE_DRIVER)) == 0u)) {
        NexusFault_Raise(NEXUS_FAULT_GATE_DRIVER);
    }

    /* The command link, but only while the bridge is live: before that,
     * silence on the bus is normal. */
    if ((fault_state == NEXUS_DRIVE_RUNNING) && fault_command_seen &&
        ((now_ms - fault_last_command_ms) >= NEXUS_CAN_TIMEOUT_MS)) {
        NexusFault_Raise(NEXUS_FAULT_CAN_TIMEOUT);
    }

    /* A bus that has gone quiet because the node dropped off it is the
     * same problem seen from the other side. */
    if ((fault_state == NEXUS_DRIVE_RUNNING) && NexusCan_Stats()->bus_off) {
        NexusFault_Raise(NEXUS_FAULT_CAN_TIMEOUT);
    }
}

/* ------------------------------------------------------------------ */
/* Transitions asked for from outside                                  */
/* ------------------------------------------------------------------ */

bool NexusFault_RequestCalibration(void)
{
    if (fault_state != NEXUS_DRIVE_IDLE) {
        return false;
    }
    fault_state = NEXUS_DRIVE_CALIBRATING;
    return true;
}

void NexusFault_CalibrationDone(bool ok)
{
    if (fault_state != NEXUS_DRIVE_CALIBRATING) {
        return;
    }
    if (ok) {
        fault_state = NEXUS_DRIVE_READY;
    } else {
        NexusFault_Raise(NEXUS_FAULT_SELF_TEST);
    }
}

bool NexusFault_RequestRun(void)
{
    /* Idle is accepted as well as ready, because nothing calibrates yet.
     * Once step 6 measures the current-sense offsets, running from idle
     * must be refused: driving a bridge with uncalibrated shunts means
     * the overcurrent check is reading the wrong numbers. */
    if ((fault_state != NEXUS_DRIVE_READY) && (fault_state != NEXUS_DRIVE_IDLE)) {
        return false;
    }
    if (fault_condition_present()) {
        return false;
    }
    if (!NexusPwm_Enable()) {
        return false;
    }
    fault_state = NEXUS_DRIVE_RUNNING;
    return true;
}

void NexusFault_RequestStop(void)
{
    if (fault_state == NEXUS_DRIVE_FAULT) {
        return;
    }
    NexusPwm_Disable();
    fault_state = NEXUS_DRIVE_READY;
}

/* ------------------------------------------------------------------ */
/* Measurements                                                        */
/* ------------------------------------------------------------------ */

void NexusFault_UpdateBus(float volts)
{
    fault_bus_volts = volts;
    fault_bus_valid = true;

    if (volts >= NEXUS_BUS_OVERVOLTAGE_V) {
        NexusFault_Raise(NEXUS_FAULT_OVERVOLTAGE);
    } else if (volts <= NEXUS_BUS_UNDERVOLTAGE_V) {
        /* Only while the bridge is live: on the bench the bus is 0 V
         * long before anyone powers the motor supply. */
        if ((fault_state == NEXUS_DRIVE_RUNNING) ||
            (fault_state == NEXUS_DRIVE_CALIBRATING)) {
            NexusFault_Raise(NEXUS_FAULT_UNDERVOLTAGE);
        }
    }
}

void NexusFault_UpdateCurrents(float amps_a, float amps_b, float amps_c)
{
    const float limit = NEXUS_CURRENT_LIMIT_A;
    float peak = amps_a < 0.0f ? -amps_a : amps_a;
    float b    = amps_b < 0.0f ? -amps_b : amps_b;
    float c    = amps_c < 0.0f ? -amps_c : amps_c;

    if (b > peak) { peak = b; }
    if (c > peak) { peak = c; }

    /* The hard limit, not the derated one: the derating shapes what is
     * asked for, this catches what actually happened. */
    if (peak > limit) {
        NexusFault_Raise(NEXUS_FAULT_OVERCURRENT);
    }
}

void NexusFault_UpdateTemperatures(float fet_hs_c, float fet_ls_c, float motor_c)
{
    if ((fet_hs_c >= NEXUS_TEMP_FET_LIMIT_C) || (fet_ls_c >= NEXUS_TEMP_FET_LIMIT_C)) {
        NexusFault_Raise(NEXUS_FAULT_OVERTEMP_FET);
    }
    if (motor_c >= NEXUS_TEMP_MOTOR_LIMIT_C) {
        NexusFault_Raise(NEXUS_FAULT_OVERTEMP_MOTOR);
    }
}

void NexusFault_NoteEncoder(bool healthy)
{
    fault_encoder_ok = healthy;
    if (!healthy) {
        NexusFault_Raise(NEXUS_FAULT_ENCODER);
    }
}

void NexusFault_NoteCommand(uint32_t now_ms)
{
    fault_last_command_ms = now_ms;
    fault_command_seen    = true;
}

/* ------------------------------------------------------------------ */
/* Limits                                                              */
/* ------------------------------------------------------------------ */

float NexusFault_CurrentLimitA(void)
{
    float span;
    float fraction;

    if (!fault_bus_valid || (fault_bus_volts >= NEXUS_CURRENT_DERATE_FROM_V)) {
        return NEXUS_CURRENT_LIMIT_A;
    }
    if (fault_bus_volts <= NEXUS_BUS_MIN_V) {
        return NEXUS_CURRENT_LIMIT_A * NEXUS_CURRENT_DERATE_FLOOR;
    }

    /* Straight line from the full limit at 40 V down to half of it at
     * 36 V, so a tired battery is asked for less and the bus does not
     * dip into the buck's dropout (sim e). */
    span     = NEXUS_CURRENT_DERATE_FROM_V - NEXUS_BUS_MIN_V;
    fraction = (fault_bus_volts - NEXUS_BUS_MIN_V) / span;
    return NEXUS_CURRENT_LIMIT_A *
           (NEXUS_CURRENT_DERATE_FLOOR + ((1.0f - NEXUS_CURRENT_DERATE_FLOOR) * fraction));
}

float NexusFault_RampCurrent(float target_a, float present_a, float dt_s)
{
    /* The whole current range may be crossed in NEXUS_CURRENT_RAMP_US,
     * so the most it may change in dt is that fraction of it. */
    const float per_second = NEXUS_CURRENT_LIMIT_A / (NEXUS_CURRENT_RAMP_US * 1e-6f);
    float step = per_second * dt_s;
    float delta = target_a - present_a;

    if (dt_s <= 0.0f) {
        return present_a;
    }
    if (delta > step) {
        return present_a + step;
    }
    if (delta < -step) {
        return present_a - step;
    }
    return target_a;
}

/* ------------------------------------------------------------------ */
/* Reporting                                                           */
/* ------------------------------------------------------------------ */

NexusDriveState NexusFault_State(void)   { return fault_state; }
uint32_t        NexusFault_Latched(void) { return fault_latched; }
NexusFault      NexusFault_First(void)   { return fault_first; }
uint32_t        NexusFault_Count(void)   { return fault_count; }
float           NexusFault_BusVoltage(void) { return fault_bus_volts; }

const char *NexusFault_Name(NexusFault fault)
{
    if ((fault < NEXUS_FAULT_NONE) || (fault >= NEXUS_FAULT_COUNT)) {
        return "?";
    }
    return fault_info[fault].name;
}
