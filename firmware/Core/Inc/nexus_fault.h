/*
 * nexus_fault - the drive's state machine, its fault registry and the
 * safety limits (firmware step 8).
 *
 * Everything that decides "may the bridge run, and if not, why not"
 * lives here, so there is one place to look when the drive refuses to
 * move. Three things in one file, because they are the same decision:
 *
 *   1. The state machine: idle -> calibrating -> ready -> running, and
 *      fault from anywhere.
 *   2. The fault registry: every fault is one bit, it latches, the
 *      first one is remembered, and each has a number the status LED
 *      blinks out so a bench test needs no debugger.
 *   3. The limits from the December simulations (README, sims d/e):
 *      the overvoltage and undervoltage thresholds, the current limit
 *      and its derating at low battery, and the current slew rate.
 *
 * Measurements come in through the Update... calls. The ADC channels
 * that feed them are step 6, and the encoder check is step 5, so until
 * those exist the matching faults simply never fire - the supervisor is
 * written to be fed, not to guess.
 */
#ifndef NEXUS_FAULT_H
#define NEXUS_FAULT_H

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* State                                                               */
/* ------------------------------------------------------------------ */

typedef enum {
    NEXUS_DRIVE_IDLE = 0,   /* powered, bridge off, nothing wrong        */
    NEXUS_DRIVE_CALIBRATING,/* measuring current offsets / encoder zero  */
    NEXUS_DRIVE_READY,      /* calibrated, bridge off, waiting for a command */
    NEXUS_DRIVE_RUNNING,    /* bridge live                               */
    NEXUS_DRIVE_FAULT       /* latched; the LED blinks the fault number  */
} NexusDriveState;

/* ------------------------------------------------------------------ */
/* Faults                                                              */
/* ------------------------------------------------------------------ */
/*
 * The number is what the LED blinks: one flash per unit, then a pause.
 * Keep them stable - they end up in the CAN status frame and in notes
 * on a bench.
 */
typedef enum {
    NEXUS_FAULT_NONE          = 0,
    NEXUS_FAULT_GATE_DRIVER   = 1, /* DRV8353 nFAULT / TIM1 break latched */
    NEXUS_FAULT_OVERVOLTAGE   = 2,
    NEXUS_FAULT_UNDERVOLTAGE  = 3,
    NEXUS_FAULT_OVERCURRENT   = 4,
    NEXUS_FAULT_OVERTEMP_FET  = 5,
    NEXUS_FAULT_OVERTEMP_MOTOR = 6,
    NEXUS_FAULT_ENCODER       = 7,
    NEXUS_FAULT_CAN_TIMEOUT   = 8,
    NEXUS_FAULT_SELF_TEST     = 9, /* a bring-up check failed */
    NEXUS_FAULT_INTERNAL      = 10,/* a HAL call failed: Error_Handler */
    NEXUS_FAULT_COUNT
} NexusFault;

#define NEXUS_FAULT_BIT(f) (1u << ((uint32_t)(f) - 1u))

/* ------------------------------------------------------------------ */
/* Limits (README sims d and e, 13 Dec)                                */
/* ------------------------------------------------------------------ */

/* Battery: 12S, 36.0 V empty to 50.4 V full, 44-48 V nominal. */
#define NEXUS_BUS_MIN_V          36.0f
#define NEXUS_BUS_MAX_V          50.4f

/* Overvoltage. The fast protection is the VBUS_FAST comparator trip at
 * 53 V, which acts in microseconds; this firmware threshold sits just
 * above it as the slower second line, for the case where the comparator
 * is misconfigured or the rise is slow. Below it, at 20 kHz, a 62 A
 * regen burst still leaves about 1.7 V of headroom (sim d). */
#define NEXUS_BUS_OVERVOLTAGE_V  54.0f

/* Undervoltage. The +12 V buck (U7) drops out somewhere near 27 V, so
 * faulting at 30 V keeps the gate drive alive long enough to shut down
 * in an orderly way, while staying below an empty battery's 36 V. */
#define NEXUS_BUS_UNDERVOLTAGE_V 30.0f

/* Current. The first motor (RO100 KV55) is rated 20 A and peaks at
 * 62 A; the sense chain saturates at 70 A. Below 40 V the limit is
 * reduced - sim e showed a 62 A step from a cold, empty battery pulling
 * the bus down towards the buck's dropout. */
#define NEXUS_CURRENT_LIMIT_A        62.0f
#define NEXUS_CURRENT_DERATE_FROM_V  40.0f
#define NEXUS_CURRENT_DERATE_FLOOR   0.5f  /* of the limit, at 36 V */

/* Slew rate. Sim e: a current step taken over about 100 us keeps the
 * bus inside both trips, while an instant step does not. The limit is
 * expressed as "the full current limit may be traversed in 100 us". */
#define NEXUS_CURRENT_RAMP_US    100.0f

/* Temperature. Starting values, to be confirmed against the FET and
 * motor datasheets: the FDMT80080DC allows 150 C at the junction, and
 * the NTCs read the board and the winding, not the junction. Note
 * README item N7: the motor channel reads low unless R39 is subtracted. */
#define NEXUS_TEMP_FET_LIMIT_C    110.0f
#define NEXUS_TEMP_MOTOR_LIMIT_C  100.0f

/* No command for this long while running = the link is gone. The robot
 * sends set_input_pos at 1 kHz, so 50 ms is fifty missed commands. */
#define NEXUS_CAN_TIMEOUT_MS      50u

/* ------------------------------------------------------------------ */
/* Interface                                                           */
/* ------------------------------------------------------------------ */

void NexusFault_Init(uint32_t now_ms);

/* Call every main-loop pass: collects the fault sources this module can
 * see by itself (the PWM break latch, the CAN link, the command
 * timeout) and keeps the state machine honest. */
void NexusFault_Service(uint32_t now_ms);

/* Latch a fault and make the power stage safe. Safe to call from an
 * interrupt, and safe to call every pass: a fault that is already
 * latched is ignored, so a condition that stays true does not pile up. */
void NexusFault_Raise(NexusFault fault);

/* Clear every latched fault and return to idle. Refused while any
 * condition is still true (the fault pin low, the bus still out of
 * range), so a fault cannot be clicked away while it is happening. */
bool NexusFault_Clear(void);

NexusDriveState NexusFault_State(void);
uint32_t        NexusFault_Latched(void);     /* bitmask of NEXUS_FAULT_BIT */
NexusFault      NexusFault_First(void);       /* the one that started it */
uint32_t        NexusFault_Count(void);       /* faults raised since boot */
const char     *NexusFault_Name(NexusFault fault);

/* Transitions asked for from outside: calibration by step 6, run and
 * stop by the CAN protocol in step 3. Each returns false if the state
 * machine will not allow it now. */
bool NexusFault_RequestCalibration(void);
void NexusFault_CalibrationDone(bool ok);
bool NexusFault_RequestRun(void);
void NexusFault_RequestStop(void);

/* Measurements. Step 6 feeds the first three, step 5 the encoder, step 3
 * the command heartbeat. Each checks its own limits. */
void NexusFault_UpdateBus(float volts);
void NexusFault_UpdateCurrents(float amps_a, float amps_b, float amps_c);
void NexusFault_UpdateTemperatures(float fet_hs_c, float fet_ls_c, float motor_c);
void NexusFault_NoteEncoder(bool healthy);
void NexusFault_NoteCommand(uint32_t now_ms);

/* The current limit allowed right now, derated for the measured bus
 * voltage. Before any measurement arrives it returns the full limit. */
float NexusFault_CurrentLimitA(void);

/* Move `present` towards `target` by no more than the slew rate allows
 * in dt_s seconds. Step 9 puts this between the commanded current and
 * the control loop. */
float NexusFault_RampCurrent(float target_a, float present_a, float dt_s);

float NexusFault_BusVoltage(void);

#endif /* NEXUS_FAULT_H */
