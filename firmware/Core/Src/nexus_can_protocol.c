#include "nexus_can_protocol.h"

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)(v >> 8);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void put_i16(uint8_t *p, int16_t v)
{
    put_u16(p, (uint16_t)v);
}

static int16_t get_i16(const uint8_t *p)
{
    uint16_t u = get_u16(p);
    return (u & 0x8000U) ? (int16_t)(-(int32_t)(uint16_t)(~u) - 1) : (int16_t)u;
}

int16_t NexusCan_ToRaw(float value, float full_scale, bool *saturated)
{
    float x = value * (32767.0f / full_scale);
    bool sat = false;
    int32_t r;

    if (!(x == x)) {            /* NaN: send zero, flag it */
        x = 0.0f;
        sat = true;
    }
    if (x >= 32767.0f) {
        r = 32767;
        sat = sat || (x > 32767.0f);
    } else if (x <= -32767.0f) {
        r = -32767;
        sat = sat || (x < -32767.0f);
    } else {
        r = (int32_t)(x + (x >= 0.0f ? 0.5f : -0.5f));
    }
    if (saturated != 0 && sat) {
        *saturated = true;
    }
    return (int16_t)r;
}

float NexusCan_FromRaw(int16_t raw, float full_scale)
{
    if (raw < -32767) {
        raw = -32767;            /* -32768 is never sent; treat it as -FS */
    }
    return (float)raw * (full_scale / 32767.0f);
}

void NexusCan_PackSetpoint(uint8_t out[NEXUS_CAN_SETPOINT_LEN],
                           const NexusCanSetpoint *sp, const NexusCanScale *sc)
{
    uint8_t i;

    out[0] = sp->seq;
    out[1] = (uint8_t)(sp->enable_mask & ((1U << NEXUS_CAN_MAX_DRIVES) - 1U));
    for (i = 0; i < NEXUS_CAN_MAX_DRIVES; i++) {
        uint8_t *p = &out[NEXUS_CAN_SETPOINT_HDR + i * NEXUS_CAN_SETPOINT_SLOT];
        put_i16(p + 0, NexusCan_ToRaw(sp->slot[i].pos_rad, sc->pos_fs_rad, 0));
        put_i16(p + 2, NexusCan_ToRaw(sp->slot[i].vel_ff_rad_s, sc->vel_fs_rad_s, 0));
        put_i16(p + 4, NexusCan_ToRaw(sp->slot[i].torque_ff_nm, sc->torque_fs_nm, 0));
    }
}

bool NexusCan_UnpackSetpointSlot(const uint8_t *data, uint8_t len, uint8_t slot,
                                 const NexusCanScale *sc, NexusCanSlotCmd *cmd,
                                 uint8_t *seq, bool *enabled)
{
    const uint8_t *p;

    if (len != NEXUS_CAN_SETPOINT_LEN || slot >= NEXUS_CAN_MAX_DRIVES) {
        return false;
    }
    p = &data[NEXUS_CAN_SETPOINT_HDR + slot * NEXUS_CAN_SETPOINT_SLOT];
    *seq = data[0];
    *enabled = (((uint32_t)data[1] >> slot) & 1U) != 0U;
    cmd->pos_rad = NexusCan_FromRaw(get_i16(p + 0), sc->pos_fs_rad);
    cmd->vel_ff_rad_s = NexusCan_FromRaw(get_i16(p + 2), sc->vel_fs_rad_s);
    cmd->torque_ff_nm = NexusCan_FromRaw(get_i16(p + 4), sc->torque_fs_nm);
    return true;
}

void NexusCan_PackStatus(uint8_t out[NEXUS_CAN_STATUS_LEN],
                         const NexusCanStatus *st, const NexusCanScale *sc)
{
    bool sat = false;

    put_i16(&out[0], NexusCan_ToRaw(st->pos_rad, sc->pos_fs_rad, &sat));
    put_i16(&out[2], NexusCan_ToRaw(st->vel_rad_s, sc->vel_fs_rad_s, &sat));
    put_i16(&out[4], NexusCan_ToRaw(st->torque_nm, sc->torque_fs_nm, &sat));
    out[6] = (uint8_t)(((uint8_t)st->state & 0x03U) | (st->flags & 0xFCU)
                       | (sat ? NEXUS_CAN_FLAG_SATURATED : 0U));
    out[7] = st->seq_echo;
}

bool NexusCan_UnpackStatus(const uint8_t *data, uint8_t len,
                           const NexusCanScale *sc, NexusCanStatus *st)
{
    if (len != NEXUS_CAN_STATUS_LEN) {
        return false;
    }
    st->pos_rad = NexusCan_FromRaw(get_i16(&data[0]), sc->pos_fs_rad);
    st->vel_rad_s = NexusCan_FromRaw(get_i16(&data[2]), sc->vel_fs_rad_s);
    st->torque_nm = NexusCan_FromRaw(get_i16(&data[4]), sc->torque_fs_nm);
    st->state = (NexusCanState)(data[6] & 0x03U);
    st->flags = (uint8_t)(data[6] & 0xFCU);
    st->seq_echo = data[7];
    return true;
}

void NexusCan_PackFault(uint8_t out[NEXUS_CAN_FAULT_LEN], const NexusCanFault *f)
{
    float mv10 = f->vbus_v * 100.0f + 0.5f;
    uint16_t v;

    if (!(mv10 > 0.0f)) {
        v = 0U;
    } else if (mv10 >= 65535.0f) {
        v = 65535U;
    } else {
        v = (uint16_t)mv10;
    }
    put_u16(&out[0], (uint16_t)(f->fault_bits & 0xFFFFU));
    put_u16(&out[2], (uint16_t)(f->fault_bits >> 16));
    put_u16(&out[4], v);
    out[6] = (uint8_t)f->temp_fet_c;
    out[7] = (uint8_t)f->temp_motor_c;
}

bool NexusCan_UnpackFault(const uint8_t *data, uint8_t len, NexusCanFault *f)
{
    if (len != NEXUS_CAN_FAULT_LEN) {
        return false;
    }
    f->fault_bits = (uint32_t)get_u16(&data[0]) | ((uint32_t)get_u16(&data[2]) << 16);
    f->vbus_v = (float)get_u16(&data[4]) * 0.01f;
    f->temp_fet_c = (int8_t)((data[6] & 0x80U) ? (int16_t)data[6] - 256 : (int16_t)data[6]);
    f->temp_motor_c = (int8_t)((data[7] & 0x80U) ? (int16_t)data[7] - 256 : (int16_t)data[7]);
    return true;
}
