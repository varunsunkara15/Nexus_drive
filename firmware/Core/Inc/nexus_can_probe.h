/*
 * nexus_can_probe - bring-up traffic for firmware step 2.
 *
 * Built only in a loopback build (CMake: -DNEXUS_CAN_MODE=LOOPBACK_INT or
 * LOOPBACK_EXT). In loopback the drive is its own bus partner, so sending
 * a frame and checking what comes back exercises the whole transport -
 * bit timing, filters, the receive interrupt, both queues, FD and BRS -
 * with no transceiver, no second node and no debugger attached. The
 * status LED shows the result.
 *
 * This is scaffolding. Step 3 replaces it with the real protocol.
 */
#ifndef NEXUS_CAN_PROBE_H
#define NEXUS_CAN_PROBE_H

#include <stdbool.h>
#include <stdint.h>

/* Identifier used by the probe frames. Inside the default filter range. */
#define NEXUS_CAN_PROBE_ID 0x010u

/* One probe frame every this many milliseconds. */
#define NEXUS_CAN_PROBE_PERIOD_MS 200u

/* How long a frame may take to come back before it counts as lost. */
#define NEXUS_CAN_PROBE_TIMEOUT_MS 20u

void NexusCanProbe_Init(uint32_t now_ms);

/* Call every main-loop pass: sends when due, and checks every frame that
 * arrives against what was sent. */
void NexusCanProbe_Update(uint32_t now_ms);

/* False once anything has gone wrong: a lost frame, a changed payload,
 * an unexpected identifier, or a full queue. */
bool NexusCanProbe_Healthy(void);

uint32_t NexusCanProbe_Sent(void);
uint32_t NexusCanProbe_Echoed(void);
uint32_t NexusCanProbe_Errors(void);

#endif /* NEXUS_CAN_PROBE_H */
