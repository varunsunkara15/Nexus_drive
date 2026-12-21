/* Host test for nexus_can_protocol.c. Golden bytes match firmware/tools/nexus_can.py.
 * Build and run from firmware/:
 *   gcc -std=c99 -Wall -Wextra -ICore/Inc test/test_can_protocol.c Core/Src/nexus_can_protocol.c -o test_can && ./test_can
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nexus_can_protocol.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static const NexusCanScale SC = {
    NEXUS_CAN_DEFAULT_POS_FS_RAD, NEXUS_CAN_DEFAULT_VEL_FS_RAD_S, NEXUS_CAN_DEFAULT_TORQUE_FS_NM
};

static void check_bytes(const uint8_t *got, const uint8_t *want, unsigned n, const char *what)
{
    if (memcmp(got, want, n) != 0) {
        unsigned i;
        printf("FAIL %s bytes:", what);
        for (i = 0; i < n; i++) {
            printf(" %02x", got[i]);
        }
        printf("\n");
        failures++;
    }
}

static void test_setpoint(void)
{
    static const uint8_t want[NEXUS_CAN_SETPOINT_LEN] = {
        0x07, 0x15,
        0xbe, 0x28, 0x00, 0xfc, 0x00, 0x07,
        0x01, 0x80, 0x00, 0x00, 0xff, 0x7f,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x5f, 0x14, 0xff, 0x7f, 0x01, 0x80,
        0xd0, 0xf5, 0x00, 0xfe, 0xff, 0xff
    };
    NexusCanSetpoint sp = { 7, 0x15, {
        { 1.0f, -2.0f, 3.5f }, { -3.14159265f, 0.0f, 64.0f }, { 0.0f, 0.0f, 0.0f },
        { 0.5f, 70.0f, -100.0f }, { -0.25f, -1.0f, -0.001f } } };
    uint8_t buf[NEXUS_CAN_SETPOINT_LEN];
    NexusCanSlotCmd cmd;
    uint8_t seq;
    bool en;

    NexusCan_PackSetpoint(buf, &sp, &SC);
    check_bytes(buf, want, sizeof want, "SETPOINT");

    CHECK(NexusCan_UnpackSetpointSlot(buf, sizeof buf, 0, &SC, &cmd, &seq, &en));
    CHECK(seq == 7 && en);
    CHECK(fabsf(cmd.pos_rad - 1.0f) < 1e-4f);
    CHECK(NexusCan_UnpackSetpointSlot(buf, sizeof buf, 1, &SC, &cmd, &seq, &en) && !en);
    CHECK(NexusCan_UnpackSetpointSlot(buf, sizeof buf, 3, &SC, &cmd, &seq, &en));
    CHECK(fabsf(cmd.vel_ff_rad_s - 64.0f) < 1e-4f && fabsf(cmd.torque_ff_nm + 64.0f) < 1e-4f);
    CHECK(!NexusCan_UnpackSetpointSlot(buf, 24, 0, &SC, &cmd, &seq, &en));
    CHECK(!NexusCan_UnpackSetpointSlot(buf, sizeof buf, 5, &SC, &cmd, &seq, &en));
}

static void test_status(void)
{
    static const uint8_t want[NEXUS_CAN_STATUS_LEN] = { 0x13, 0x04, 0x00, 0xfa, 0x80, 0x18, 0x22, 0xab };
    NexusCanStatus st = { 0.1f, -3.0f, 12.25f, NEXUS_CAN_STATE_CLOSED_LOOP, NEXUS_CAN_FLAG_DERATED, 0xab };
    NexusCanStatus back;
    uint8_t buf[NEXUS_CAN_STATUS_LEN];

    NexusCan_PackStatus(buf, &st, &SC);
    check_bytes(buf, want, sizeof want, "STATUS");
    CHECK(NexusCan_UnpackStatus(buf, sizeof buf, &SC, &back));
    CHECK(back.state == NEXUS_CAN_STATE_CLOSED_LOOP && back.flags == NEXUS_CAN_FLAG_DERATED);
    CHECK(back.seq_echo == 0xab && fabsf(back.torque_nm - 12.25f) < 2e-3f);
    CHECK(!NexusCan_UnpackStatus(buf, 7, &SC, &back));

    st.pos_rad = 4.0f;                         /* beyond +pi full scale */
    NexusCan_PackStatus(buf, &st, &SC);
    CHECK((buf[6] & NEXUS_CAN_FLAG_SATURATED) != 0);
    CHECK(buf[0] == 0xff && buf[1] == 0x7f);
}

static void test_fault(void)
{
    static const uint8_t want[NEXUS_CAN_FAULT_LEN] = { 0x05, 0x00, 0x00, 0x80, 0xb0, 0x13, 0x55, 0xf4 };
    NexusCanFault f = { 0x80000005UL, 50.4f, 85, -12 };
    NexusCanFault back;
    uint8_t buf[NEXUS_CAN_FAULT_LEN];

    NexusCan_PackFault(buf, &f);
    check_bytes(buf, want, sizeof want, "FAULT");
    CHECK(NexusCan_UnpackFault(buf, sizeof buf, &back));
    CHECK(back.fault_bits == 0x80000005UL && back.temp_fet_c == 85 && back.temp_motor_c == -12);
    CHECK(fabsf(back.vbus_v - 50.4f) < 1e-3f);
}

int main(void)
{
    test_setpoint();
    test_status();
    test_fault();
    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
