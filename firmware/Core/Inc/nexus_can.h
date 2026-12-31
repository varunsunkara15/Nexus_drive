/*
 * nexus_can - CAN-FD transport for the Nexus Drive (firmware step 2).
 *
 * This layer moves frames, nothing else. It knows about bit timing,
 * hardware filters, queues and bus errors; it does not know what any
 * frame means. The protocol (ODrive CANSimple or our own, item U8) sits
 * on top of it in step 3, so that decision cannot hold this file up.
 *
 * Bus settings are the team standard (docs/usb-adapter-notes.md, U5):
 * CAN-FD with BRS, 1 Mbit/s nominal, 2.5 Mbit/s data, 87.5 % sample
 * point in both phases, from the 80 MHz FDCAN clock.
 *
 * All functions are for the main loop only, never for an interrupt.
 * The only part that runs in interrupt context is the receive callback,
 * which fills the receive queue.
 */
#ifndef NEXUS_CAN_H
#define NEXUS_CAN_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32g4xx_hal.h"

/* Longest CAN-FD payload. */
#define NEXUS_CAN_MAX_PAYLOAD 64u

/* Software queues, in frames. Powers of two. The hardware FIFOs on the
 * STM32G4 are only 3 frames deep, which is not enough at 1 kHz command
 * rate if the main loop is busy, so both directions are buffered here. */
#define NEXUS_CAN_RX_QUEUE_LEN 16u
#define NEXUS_CAN_TX_QUEUE_LEN 8u

/* Time in bus-off before the node restarts itself. */
#define NEXUS_CAN_BUS_OFF_RECOVERY_MS 200u

/* Data bit rate. The nominal rate is always 1 Mbit/s: the robot's buses
 * run that, and the ODrive S1s on them cannot be changed.
 * Adding a rate = one row in nexus_can.c's table, nothing else (U5). */
typedef enum {
    NEXUS_CAN_DATA_2M5 = 0, /* what the robot runs today: the default */
    NEXUS_CAN_DATA_5M,      /* ready for 7 drives per bus (U7) */
    NEXUS_CAN_DATA_RATE_COUNT
} NexusCanDataRate;

typedef enum {
    /* Normal: transceiver awake, frames go on the wire. */
    NEXUS_CAN_MODE_NORMAL = 0,
    /* Internal loopback: frames never leave the chip and the transceiver
     * is kept in standby. Needs no transceiver, no second node and no
     * termination, so the whole transport can be tested on a bare
     * NUCLEO. The bus is not disturbed even if the board is plugged in. */
    NEXUS_CAN_MODE_LOOPBACK_INTERNAL,
    /* External loopback: real bits on the wire, and the node receives
     * its own frames. For checking bit time and sample point on a scope.
     * Needs a transceiver and termination; do not use on a live bus. */
    NEXUS_CAN_MODE_LOOPBACK_EXTERNAL
} NexusCanMode;

typedef struct {
    uint32_t id;                           /* 11-bit standard identifier */
    uint8_t  data[NEXUS_CAN_MAX_PAYLOAD];
    uint8_t  len;                          /* payload bytes, 0..64 */
    bool     fd;                           /* CAN-FD frame (not classic) */
    bool     brs;                          /* payload at the data rate */
    bool     esi;                          /* sender was error passive (receive only) */
    uint32_t timestamp_ms;                 /* HAL_GetTick() when queued */
} NexusCanFrame;

typedef struct {
    uint32_t rx_frames;      /* frames handed to the application */
    uint32_t tx_frames;      /* frames given to the hardware */
    uint32_t rx_lost_hw;     /* hardware FIFO overflowed (service too slow) */
    uint32_t rx_dropped;     /* software receive queue was full */
    uint32_t tx_dropped;     /* software transmit queue was full */
    uint32_t bus_off_count;
    uint32_t error_passive_count;
    uint32_t restarts;       /* bus-off recoveries performed */
    uint8_t  tx_error_count; /* TEC */
    uint8_t  rx_error_count; /* REC */
    uint8_t  last_error;     /* LEC, arbitration phase */
    uint8_t  last_data_error;/* DLEC, data phase */
    bool     bus_off;
    bool     error_passive;
    bool     warning;        /* an error counter has passed 96 */
} NexusCanStats;

typedef struct {
    NexusCanDataRate data_rate;
    NexusCanMode     mode;
    /* Hardware filter: standard IDs from low to high reach the receive
     * queue, everything else is dropped by the hardware and never costs
     * the MCU an interrupt. 0x000..0x7FF accepts everything. Step 3
     * narrows this to the node's own ID range. */
    uint16_t         filter_id_low;
    uint16_t         filter_id_high;
} NexusCanConfig;

/* Fill cfg with the defaults: 2.5 Mbit/s data, normal mode, accept all. */
void NexusCan_DefaultConfig(NexusCanConfig *cfg);

/* Set up and start the peripheral. Call after MX_FDCAN1_Init(), which
 * leaves the handle ready but without filters, delay compensation or
 * interrupts. Returns false if any HAL call fails. */
bool NexusCan_Init(FDCAN_HandleTypeDef *handle, const NexusCanConfig *cfg);

/* Queue a frame. Never blocks and never waits for the bus. Returns false
 * if the transmit queue is full (counted in stats.tx_dropped), or if the
 * frame itself is impossible: more than 64 bytes, or more than 8 bytes in
 * a classic (non-FD) frame. */
bool NexusCan_Send(const NexusCanFrame *frame);

/* Take the oldest received frame. Returns false when none is waiting. */
bool NexusCan_Receive(NexusCanFrame *frame);

/* Call every main-loop pass: drains the transmit queue, refreshes the
 * error counters and recovers from bus-off. */
void NexusCan_Service(uint32_t now_ms);

const NexusCanStats *NexusCan_Stats(void);

/* Switch the data bit rate while running (item U7: the robot may move to
 * 5 Mbit/s). The node is restarted, so frames still in the queues are
 * lost and the error counters are cleared by the hardware; the statistics
 * kept here survive. Every node on the bus has to change, so this is a
 * command from the host, never a decision the drive takes by itself. */
bool NexusCan_SetDataRate(NexusCanDataRate rate);

/* The configured rates, for the status frame and the console. */
uint32_t NexusCan_NominalBitrate(void);
uint32_t NexusCan_DataBitrate(void);
uint8_t  NexusCan_TdcOffset(void);

/* Bring-up check, for a loopback build: sends a classic 8-byte frame and
 * an FD/BRS 64-byte frame to itself and compares what comes back.
 * Returns true only if both arrive unchanged. */
bool NexusCan_LoopbackSelfTest(uint32_t timeout_ms);

#endif /* NEXUS_CAN_H */
