#include "nexus_can_probe.h"

#include <string.h>

#include "nexus_can.h"

static NexusCanFrame probe_sent;      /* the frame still waiting for its echo */
static uint32_t probe_due_ms;
static uint32_t probe_sent_at_ms;
static bool     probe_waiting;
static uint32_t probe_count_sent;
static uint32_t probe_count_echoed;
static uint32_t probe_count_errors;
static uint32_t probe_seq;

void NexusCanProbe_Init(uint32_t now_ms)
{
    memset(&probe_sent, 0, sizeof(probe_sent));
    probe_due_ms       = now_ms;
    probe_sent_at_ms   = now_ms;
    probe_waiting      = false;
    probe_count_sent   = 0u;
    probe_count_echoed = 0u;
    probe_count_errors = 0u;
    probe_seq          = 0u;
}

static void probe_build(NexusCanFrame *frame, uint32_t seq)
{
    memset(frame, 0, sizeof(*frame));
    frame->id  = NEXUS_CAN_PROBE_ID;
    frame->fd  = true;
    frame->brs = true;
    /* 24 bytes: more than a classic frame can hold, so a wrong payload
     * length or a dropped bit-rate switch shows up immediately. */
    frame->len = 24u;
    frame->data[0] = (uint8_t)(seq);
    frame->data[1] = (uint8_t)(seq >> 8);
    frame->data[2] = (uint8_t)(seq >> 16);
    frame->data[3] = (uint8_t)(seq >> 24);
    for (uint8_t i = 4u; i < frame->len; i++) {
        /* A walking pattern, so a stuck or shifted byte is visible. */
        frame->data[i] = (uint8_t)(i * 7u + seq);
    }
}

void NexusCanProbe_Update(uint32_t now_ms)
{
    NexusCanFrame got;

    /* Check everything that has arrived. */
    while (NexusCan_Receive(&got)) {
        if (!probe_waiting || (got.id != probe_sent.id) ||
            (got.len != probe_sent.len) || !got.fd || !got.brs ||
            (memcmp(got.data, probe_sent.data, probe_sent.len) != 0)) {
            probe_count_errors++;
        } else {
            probe_count_echoed++;
        }
        probe_waiting = false;
    }

    /* A frame that never came back. */
    if (probe_waiting && ((now_ms - probe_sent_at_ms) >= NEXUS_CAN_PROBE_TIMEOUT_MS)) {
        probe_count_errors++;
        probe_waiting = false;
    }

    if ((int32_t)(now_ms - probe_due_ms) < 0) {
        return;
    }
    probe_due_ms = now_ms + NEXUS_CAN_PROBE_PERIOD_MS;

    probe_build(&probe_sent, probe_seq++);
    if (NexusCan_Send(&probe_sent)) {
        probe_count_sent++;
        probe_sent_at_ms = now_ms;
        probe_waiting    = true;
    } else {
        probe_count_errors++;
    }
}

bool NexusCanProbe_Healthy(void)
{
    const NexusCanStats *stats = NexusCan_Stats();

    return (probe_count_errors == 0u) &&
           (stats->rx_dropped == 0u) && (stats->tx_dropped == 0u) &&
           (stats->rx_lost_hw == 0u) && !stats->bus_off;
}

uint32_t NexusCanProbe_Sent(void)   { return probe_count_sent; }
uint32_t NexusCanProbe_Echoed(void) { return probe_count_echoed; }
uint32_t NexusCanProbe_Errors(void) { return probe_count_errors; }
