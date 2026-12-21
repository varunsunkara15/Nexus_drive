#ifndef NEXUS_CAN_PROTOCOL_H
#define NEXUS_CAN_PROTOCOL_H

/* Nexus Drive CAN-FD protocol, version 1. Spec: docs/can-protocol.md.
 *
 * One bus per leg, up to 5 drives, 1 Mbit/s nominal / 2.5 Mbit/s data, BRS on,
 * 11-bit IDs. Each 1 kHz cycle: the main controller sends one SETPOINT frame
 * for every drive on the bus; each drive answers with one STATUS frame.
 *
 * Pure packing code: no HAL calls, so it builds and tests on a PC.
 * All multi-byte fields are little-endian. */

#include <stdbool.h>
#include <stdint.h>

#define NEXUS_CAN_PROTOCOL_VERSION 1U
#define NEXUS_CAN_MAX_DRIVES       5U   /* slots 0..4 on one leg bus */

/* 11-bit IDs. Lower ID wins arbitration. */
#define NEXUS_CAN_ID_ESTOP         0x010U  /* controller -> all, 0 bytes */
#define NEXUS_CAN_ID_SETPOINT      0x020U  /* controller -> all, 32 bytes, 1 kHz */
#define NEXUS_CAN_ID_STATUS_BASE   0x100U  /* + slot, drive -> controller, 8 bytes, 1 kHz */
#define NEXUS_CAN_ID_FAULT_BASE    0x140U  /* + slot, drive -> controller, 8 bytes, on change */
#define NEXUS_CAN_ID_CONFIG_REQ    0x600U  /* + slot, reserved for parameter access */
#define NEXUS_CAN_ID_CONFIG_RSP    0x680U  /* + slot, reserved for parameter access */

#define NEXUS_CAN_SETPOINT_HDR     2U
#define NEXUS_CAN_SETPOINT_SLOT    6U
#define NEXUS_CAN_SETPOINT_LEN     32U  /* 2 + 5 x 6 = 32, an exact CAN-FD length */
#define NEXUS_CAN_STATUS_LEN       8U
#define NEXUS_CAN_FAULT_LEN        8U

/* Drive state, STATUS byte 6 bits 0-1. */
typedef enum {
    NEXUS_CAN_STATE_IDLE        = 0,  /* PWM off */
    NEXUS_CAN_STATE_CALIBRATING = 1,
    NEXUS_CAN_STATE_CLOSED_LOOP = 2,
    NEXUS_CAN_STATE_FAULT       = 3   /* PWM off; details in the FAULT frame */
} NexusCanState;

/* STATUS byte 6 bits 2-7. */
#define NEXUS_CAN_FLAG_SATURATED   (1U << 2)  /* a value hit its full scale this cycle */
#define NEXUS_CAN_FLAG_WATCHDOG    (1U << 3)  /* disarmed: no SETPOINT within the timeout */
#define NEXUS_CAN_FLAG_ESTOP       (1U << 4)  /* ESTOP latched until the enable bit is cleared */
#define NEXUS_CAN_FLAG_DERATED     (1U << 5)  /* current limit reduced (temperature or VBUS) */

/* Full-scale values: raw +/-32767 maps to +/-fs. Joint (output) side units.
 * Both ends of the bus must use the same values; they are drive config. */
typedef struct {
    float pos_fs_rad;
    float vel_fs_rad_s;
    float torque_fs_nm;
} NexusCanScale;

#define NEXUS_CAN_DEFAULT_POS_FS_RAD    3.14159265f
#define NEXUS_CAN_DEFAULT_VEL_FS_RAD_S  64.0f
#define NEXUS_CAN_DEFAULT_TORQUE_FS_NM  64.0f

typedef struct {
    float pos_rad;
    float vel_ff_rad_s;
    float torque_ff_nm;
} NexusCanSlotCmd;

typedef struct {
    uint8_t seq;
    uint8_t enable_mask;                      /* bit n: slot n closed loop */
    NexusCanSlotCmd slot[NEXUS_CAN_MAX_DRIVES];
} NexusCanSetpoint;

typedef struct {
    float pos_rad;
    float vel_rad_s;
    float torque_nm;   /* estimate, from Iq x Kt */
    NexusCanState state;
    uint8_t flags;     /* NEXUS_CAN_FLAG_* */
    uint8_t seq_echo;  /* seq of the SETPOINT this answers */
} NexusCanStatus;

typedef struct {
    uint32_t fault_bits;
    float vbus_v;          /* sent in 10 mV steps */
    int8_t temp_fet_c;
    int8_t temp_motor_c;
} NexusCanFault;

/* Scaling. ToRaw rounds, clamps to +/-32767 and sets *saturated (if given). */
int16_t NexusCan_ToRaw(float value, float full_scale, bool *saturated);
float   NexusCan_FromRaw(int16_t raw, float full_scale);

/* SETPOINT: Pack is controller side (and tests); UnpackSlot is drive side.
 * UnpackSlot returns false on a wrong length or slot. */
void NexusCan_PackSetpoint(uint8_t out[NEXUS_CAN_SETPOINT_LEN],
                           const NexusCanSetpoint *sp, const NexusCanScale *sc);
bool NexusCan_UnpackSetpointSlot(const uint8_t *data, uint8_t len, uint8_t slot,
                                 const NexusCanScale *sc, NexusCanSlotCmd *cmd,
                                 uint8_t *seq, bool *enabled);

/* STATUS: Pack is drive side. It ORs NEXUS_CAN_FLAG_SATURATED into the flags
 * if any value clamps. Unpack returns false on a wrong length. */
void NexusCan_PackStatus(uint8_t out[NEXUS_CAN_STATUS_LEN],
                         const NexusCanStatus *st, const NexusCanScale *sc);
bool NexusCan_UnpackStatus(const uint8_t *data, uint8_t len,
                           const NexusCanScale *sc, NexusCanStatus *st);

void NexusCan_PackFault(uint8_t out[NEXUS_CAN_FAULT_LEN], const NexusCanFault *f);
bool NexusCan_UnpackFault(const uint8_t *data, uint8_t len, NexusCanFault *f);

#endif
