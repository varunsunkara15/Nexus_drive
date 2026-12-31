/*
 * nexus_can - CAN-FD transport for the Nexus Drive (firmware step 2).
 * See Core/Inc/nexus_can.h for what this layer does and does not do.
 */
#include "nexus_can.h"

#include <string.h>

#include "main.h"   /* CAN_STB_Pin and the other generated pin names */

/* ------------------------------------------------------------------ */
/* Bit timing                                                          */
/* ------------------------------------------------------------------ */
/*
 * One row per data bit rate (item U5: keep the timing in one place,
 * because the robot may move to 5 Mbit/s later).
 *
 * The FDCAN kernel clock is 80 MHz, so one time quantum is 12.5 ns with
 * a prescaler of 1. A bit is (1 sync + seg1 + seg2) quanta, and the
 * sample point sits at the end of seg1:
 *
 *   nominal 1 Mbit/s : 1 + 69 + 10 = 80 tq x 12.5 ns = 1000 ns, 87.5 %
 *   data 2.5 Mbit/s  : 1 + 27 +  4 = 32 tq x 12.5 ns =  400 ns, 87.5 %
 *   data 5 Mbit/s    : 1 + 13 +  2 = 16 tq x 12.5 ns =  200 ns, 87.5 %
 *
 * 87.5 % in both phases is the team standard, taken from the robot's
 * stm32_zeuss firmware, and the ODrive S1s on the same bus need it.
 *
 * tdc_offset is transmitter delay compensation (item U4). While the
 * payload is sent at the data rate, the node samples its own transmitted
 * bits after the loop delay through the transceiver. The offset tells it
 * where in the bit to look, and it must land ON the sample point, not
 * merely past the transceiver delay: the robot's first attempt at
 * 5 Mbit/s failed with 20 tq (250 ns), which is past the end of a 200 ns
 * bit. So the offset is the same number of quanta as seg1 + 1.
 */
typedef struct {
    uint16_t data_seg1;
    uint8_t  data_seg2;
    uint8_t  data_sjw;
    uint8_t  tdc_offset;  /* data time quanta */
    uint32_t bitrate;     /* bit/s, for reporting only */
} NexusCanTiming;

#define NEXUS_CAN_NOMINAL_PRESCALER 1u
#define NEXUS_CAN_NOMINAL_SEG1      69u
#define NEXUS_CAN_NOMINAL_SEG2      10u
#define NEXUS_CAN_NOMINAL_SJW       10u
#define NEXUS_CAN_NOMINAL_BITRATE   1000000u

static const NexusCanTiming nexus_can_timing[NEXUS_CAN_DATA_RATE_COUNT] = {
    [NEXUS_CAN_DATA_2M5] = { .data_seg1 = 27u, .data_seg2 = 4u, .data_sjw = 4u,
                             .tdc_offset = 28u, .bitrate = 2500000u },
    [NEXUS_CAN_DATA_5M]  = { .data_seg1 = 13u, .data_seg2 = 2u, .data_sjw = 2u,
                             .tdc_offset = 14u, .bitrate = 5000000u },
};

/* ------------------------------------------------------------------ */
/* Module state                                                        */
/* ------------------------------------------------------------------ */

static FDCAN_HandleTypeDef *nexus_can_handle;
static NexusCanConfig       nexus_can_cfg;
static NexusCanStats        nexus_can_stats;
static bool                 nexus_can_ready;
static uint32_t             nexus_can_bus_off_since_ms;

/* Receive queue: written by the interrupt, read by the main loop. */
static NexusCanFrame        nexus_can_rx[NEXUS_CAN_RX_QUEUE_LEN];
static volatile uint32_t    nexus_can_rx_head;  /* next write slot */
static volatile uint32_t    nexus_can_rx_tail;  /* next read slot  */

/* Transmit queue: main loop only, both ends. */
static NexusCanFrame        nexus_can_tx[NEXUS_CAN_TX_QUEUE_LEN];
static uint32_t             nexus_can_tx_head;
static uint32_t             nexus_can_tx_tail;

/* ------------------------------------------------------------------ */
/* Payload length <-> DLC code                                         */
/* ------------------------------------------------------------------ */
/*
 * CAN-FD does not carry a byte count but a 4-bit code. Codes 0..8 mean
 * 0..8 bytes; above that only 12, 16, 20, 24, 32, 48 and 64 exist. A
 * payload of another length is padded with zeros to the next size up,
 * which is what every FD stack does.
 */
static const uint8_t nexus_can_dlc_bytes[16] = {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 16u, 20u, 24u, 32u, 48u, 64u
};

static uint8_t nexus_can_len_to_dlc(uint8_t len)
{
    for (uint8_t code = 0u; code < 16u; code++) {
        if (nexus_can_dlc_bytes[code] >= len) {
            return code;
        }
    }
    return 15u; /* 64 bytes */
}

static uint8_t nexus_can_dlc_to_len(uint32_t dlc_code)
{
    return nexus_can_dlc_bytes[dlc_code & 0x0Fu];
}

/* ------------------------------------------------------------------ */
/* The CAN transceiver standby pin                                     */
/* ------------------------------------------------------------------ */
/*
 * TCAN1042GV: STB low = normal, STB high = standby (receiver only, the
 * driver is off). MX_GPIO_Init() leaves it high, so nothing can reach
 * the bus until this module decides it may. In internal loopback the pin
 * stays high on purpose, so a board plugged into a live bus cannot
 * disturb it while the firmware is being tested.
 */
static void nexus_can_set_transceiver(bool awake)
{
    HAL_GPIO_WritePin(CAN_STB_GPIO_Port, CAN_STB_Pin,
                      awake ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/* ------------------------------------------------------------------ */
/* Hardware transmit                                                   */
/* ------------------------------------------------------------------ */

static bool nexus_can_push_to_hardware(const NexusCanFrame *frame)
{
    FDCAN_TxHeaderTypeDef header;
    uint8_t payload[NEXUS_CAN_MAX_PAYLOAD];
    uint8_t dlc = nexus_can_len_to_dlc(frame->len);

    if (HAL_FDCAN_GetTxFifoFreeLevel(nexus_can_handle) == 0u) {
        return false;
    }

    memset(payload, 0, sizeof(payload));
    memcpy(payload, frame->data, frame->len);

    header.Identifier          = frame->id;
    header.IdType              = FDCAN_STANDARD_ID;
    header.TxFrameType         = FDCAN_DATA_FRAME;
    header.DataLength          = dlc;
    header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    header.BitRateSwitch       = frame->brs ? FDCAN_BRS_ON : FDCAN_BRS_OFF;
    header.FDFormat            = frame->fd ? FDCAN_FD_CAN : FDCAN_CLASSIC_CAN;
    header.TxEventFifoControl  = FDCAN_NO_TX_EVENTS;
    header.MessageMarker       = 0u;

    if (HAL_FDCAN_AddMessageToTxFifoQ(nexus_can_handle, &header, payload) != HAL_OK) {
        return false;
    }

    nexus_can_stats.tx_frames++;
    return true;
}

static void nexus_can_drain_tx(void)
{
    while (nexus_can_tx_tail != nexus_can_tx_head) {
        if (!nexus_can_push_to_hardware(&nexus_can_tx[nexus_can_tx_tail])) {
            return; /* hardware FIFO full; try again next service call */
        }
        nexus_can_tx_tail = (nexus_can_tx_tail + 1u) % NEXUS_CAN_TX_QUEUE_LEN;
    }
}

/* ------------------------------------------------------------------ */
/* Receive, in interrupt context                                       */
/* ------------------------------------------------------------------ */

void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs)
{
    FDCAN_RxHeaderTypeDef header;
    uint8_t payload[NEXUS_CAN_MAX_PAYLOAD];

    if (hfdcan != nexus_can_handle) {
        return;
    }

    if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_MESSAGE_LOST) != 0u) {
        /* The hardware FIFO (3 frames) overflowed before we emptied it. */
        nexus_can_stats.rx_lost_hw++;
    }

    while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO0) > 0u) {
        uint32_t next;

        if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &header, payload) != HAL_OK) {
            return;
        }

        next = (nexus_can_rx_head + 1u) % NEXUS_CAN_RX_QUEUE_LEN;
        if (next == nexus_can_rx_tail) {
            /* Software queue full: the newest frame is dropped and
             * counted. On a control bus the newest command is usually
             * the one worth keeping, so step 3 may well overwrite the
             * oldest instead once it knows what the frames mean. */
            nexus_can_stats.rx_dropped++;
            continue;
        }

        NexusCanFrame *slot = &nexus_can_rx[nexus_can_rx_head];
        slot->id           = header.Identifier;
        slot->len          = nexus_can_dlc_to_len(header.DataLength);
        slot->fd           = (header.FDFormat == FDCAN_FD_CAN);
        slot->brs          = (header.BitRateSwitch == FDCAN_BRS_ON);
        slot->esi          = (header.ErrorStateIndicator == FDCAN_ESI_PASSIVE);
        slot->timestamp_ms = HAL_GetTick();
        memcpy(slot->data, payload, slot->len);

        nexus_can_rx_head = next;
    }
}

/*
 * FDCAN1 interrupt line 0. CubeMX was not asked to enable this interrupt,
 * so stm32g4xx_it.c does not contain this handler and the startup file's
 * weak default is overridden here. If the NVIC entry is ever ticked in
 * nexus_drive.ioc, the generated handler will clash with this one at
 * link time: delete this function then, nothing else changes.
 */
void FDCAN1_IT0_IRQHandler(void)
{
    HAL_FDCAN_IRQHandler(nexus_can_handle);
}

/* ------------------------------------------------------------------ */
/* Set-up                                                              */
/* ------------------------------------------------------------------ */

void NexusCan_DefaultConfig(NexusCanConfig *cfg)
{
    if (cfg == NULL) {
        return;
    }
    cfg->data_rate     = NEXUS_CAN_DATA_2M5;
    cfg->mode          = NEXUS_CAN_MODE_NORMAL;
    cfg->filter_id_low  = 0x000u;
    cfg->filter_id_high = 0x7FFu;
}

static uint32_t nexus_can_hal_mode(NexusCanMode mode)
{
    switch (mode) {
        case NEXUS_CAN_MODE_LOOPBACK_INTERNAL: return FDCAN_MODE_INTERNAL_LOOPBACK;
        case NEXUS_CAN_MODE_LOOPBACK_EXTERNAL: return FDCAN_MODE_EXTERNAL_LOOPBACK;
        case NEXUS_CAN_MODE_NORMAL:
        default:                               return FDCAN_MODE_NORMAL;
    }
}

bool NexusCan_Init(FDCAN_HandleTypeDef *handle, const NexusCanConfig *cfg)
{
    FDCAN_FilterTypeDef filter;
    const NexusCanTiming *timing;

    if ((handle == NULL) || (cfg == NULL) || (cfg->data_rate >= NEXUS_CAN_DATA_RATE_COUNT)) {
        return false;
    }

    nexus_can_handle = handle;
    nexus_can_cfg    = *cfg;
    nexus_can_ready  = false;
    timing           = &nexus_can_timing[cfg->data_rate];

    memset(&nexus_can_stats, 0, sizeof(nexus_can_stats));
    nexus_can_rx_head = 0u;
    nexus_can_rx_tail = 0u;
    nexus_can_tx_head = 0u;
    nexus_can_tx_tail = 0u;

    /*
     * MX_FDCAN1_Init() has run and left the peripheral in init mode, but
     * with CubeMX's values: no filters, and no way to express the mode or
     * delay compensation. Overwrite the fields that matter and run
     * HAL_FDCAN_Init() again; it does not touch the pins or the clock the
     * second time, so the generated code stays untouched (and can be
     * regenerated) while this module owns the bus settings.
     */
    handle->Init.FrameFormat         = FDCAN_FRAME_FD_BRS;
    handle->Init.Mode                = nexus_can_hal_mode(cfg->mode);
    /* Retransmission off: on a 1 kHz control bus a frame that had to be
     * retried is already stale, and the next one is on its way. Errors
     * are counted instead, and show up in the statistics. */
    handle->Init.AutoRetransmission  = DISABLE;
    handle->Init.TransmitPause       = DISABLE;
    handle->Init.ProtocolException   = DISABLE;
    handle->Init.NominalPrescaler    = NEXUS_CAN_NOMINAL_PRESCALER;
    handle->Init.NominalSyncJumpWidth = NEXUS_CAN_NOMINAL_SJW;
    handle->Init.NominalTimeSeg1     = NEXUS_CAN_NOMINAL_SEG1;
    handle->Init.NominalTimeSeg2     = NEXUS_CAN_NOMINAL_SEG2;
    handle->Init.DataPrescaler       = 1u;
    handle->Init.DataSyncJumpWidth   = timing->data_sjw;
    handle->Init.DataTimeSeg1        = timing->data_seg1;
    handle->Init.DataTimeSeg2        = timing->data_seg2;
    handle->Init.StdFiltersNbr       = 1u;  /* message RAM for one range filter */
    handle->Init.ExtFiltersNbr       = 0u;  /* the robot uses 11-bit IDs only */
    handle->Init.TxFifoQueueMode     = FDCAN_TX_FIFO_OPERATION;

    if (HAL_FDCAN_Init(handle) != HAL_OK) {
        return false;
    }

    /* One range filter into FIFO 0. Everything outside it, and every
     * remote frame, is dropped by the hardware: no interrupt, no cost. */
    filter.IdType       = FDCAN_STANDARD_ID;
    filter.FilterIndex   = 0u;
    filter.FilterType    = FDCAN_FILTER_RANGE;
    filter.FilterConfig  = FDCAN_FILTER_TO_RXFIFO0;
    filter.FilterID1     = cfg->filter_id_low;
    filter.FilterID2     = cfg->filter_id_high;
    if (HAL_FDCAN_ConfigFilter(handle, &filter) != HAL_OK) {
        return false;
    }
    if (HAL_FDCAN_ConfigGlobalFilter(handle, FDCAN_REJECT, FDCAN_REJECT,
                                     FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK) {
        return false;
    }

    /* Transmitter delay compensation (U4), before the node starts. */
    if (HAL_FDCAN_ConfigTxDelayCompensation(handle, timing->tdc_offset, 0u) != HAL_OK) {
        return false;
    }
    if (HAL_FDCAN_EnableTxDelayCompensation(handle) != HAL_OK) {
        return false;
    }

    if (HAL_FDCAN_ActivateNotification(handle,
                                       FDCAN_IT_RX_FIFO0_NEW_MESSAGE |
                                       FDCAN_IT_RX_FIFO0_MESSAGE_LOST,
                                       0u) != HAL_OK) {
        return false;
    }
    /* Priority 5: below the current-control interrupt that step 9 adds,
     * above the housekeeping. */
    HAL_NVIC_SetPriority(FDCAN1_IT0_IRQn, 5u, 0u);
    HAL_NVIC_EnableIRQ(FDCAN1_IT0_IRQn);

    nexus_can_set_transceiver(cfg->mode != NEXUS_CAN_MODE_LOOPBACK_INTERNAL);

    if (HAL_FDCAN_Start(handle) != HAL_OK) {
        return false;
    }

    nexus_can_ready = true;
    return true;
}

/* ------------------------------------------------------------------ */
/* Sending and receiving                                               */
/* ------------------------------------------------------------------ */

bool NexusCan_Send(const NexusCanFrame *frame)
{
    uint32_t next;

    if (!nexus_can_ready || (frame == NULL) || (frame->len > NEXUS_CAN_MAX_PAYLOAD)) {
        return false;
    }
    if (!frame->fd && (frame->len > 8u)) {
        return false; /* a classic frame cannot carry more than 8 bytes */
    }

    /* Straight to the hardware when nothing is queued ahead of it. */
    if ((nexus_can_tx_tail == nexus_can_tx_head) && nexus_can_push_to_hardware(frame)) {
        return true;
    }

    next = (nexus_can_tx_head + 1u) % NEXUS_CAN_TX_QUEUE_LEN;
    if (next == nexus_can_tx_tail) {
        nexus_can_stats.tx_dropped++;
        return false;
    }
    nexus_can_tx[nexus_can_tx_head] = *frame;
    nexus_can_tx_head = next;
    return true;
}

bool NexusCan_Receive(NexusCanFrame *frame)
{
    if ((frame == NULL) || (nexus_can_rx_tail == nexus_can_rx_head)) {
        return false;
    }
    *frame = nexus_can_rx[nexus_can_rx_tail];
    nexus_can_rx_tail = (nexus_can_rx_tail + 1u) % NEXUS_CAN_RX_QUEUE_LEN;
    nexus_can_stats.rx_frames++;
    return true;
}

/* ------------------------------------------------------------------ */
/* Housekeeping                                                        */
/* ------------------------------------------------------------------ */

void NexusCan_Service(uint32_t now_ms)
{
    FDCAN_ProtocolStatusTypeDef status;
    FDCAN_ErrorCountersTypeDef counters;
    bool was_bus_off;
    bool was_error_passive;

    if (!nexus_can_ready) {
        return;
    }

    nexus_can_drain_tx();

    if (HAL_FDCAN_GetProtocolStatus(nexus_can_handle, &status) != HAL_OK) {
        return;
    }
    (void)HAL_FDCAN_GetErrorCounters(nexus_can_handle, &counters);

    was_bus_off       = nexus_can_stats.bus_off;
    was_error_passive = nexus_can_stats.error_passive;

    nexus_can_stats.bus_off         = (status.BusOff != 0u);
    nexus_can_stats.error_passive   = (status.ErrorPassive != 0u);
    nexus_can_stats.warning         = (status.Warning != 0u);
    nexus_can_stats.last_error      = (uint8_t)status.LastErrorCode;
    nexus_can_stats.last_data_error = (uint8_t)status.DataLastErrorCode;
    nexus_can_stats.tx_error_count  = (uint8_t)counters.TxErrorCnt;
    nexus_can_stats.rx_error_count  = (uint8_t)counters.RxErrorCnt;

    if (nexus_can_stats.error_passive && !was_error_passive) {
        nexus_can_stats.error_passive_count++;
    }

    /*
     * Bus-off. The peripheral puts itself back into init mode and stops,
     * so nothing is sent or received until the firmware restarts it.
     * The wait before restarting keeps a broken bus (a short, or a node
     * holding the line dominant) from being hammered: after the restart
     * the hardware still waits for 129 idle bit times of its own accord.
     */
    if (nexus_can_stats.bus_off) {
        if (!was_bus_off) {
            nexus_can_stats.bus_off_count++;
            nexus_can_bus_off_since_ms = now_ms;
        } else if ((now_ms - nexus_can_bus_off_since_ms) >= NEXUS_CAN_BUS_OFF_RECOVERY_MS) {
            if ((HAL_FDCAN_Stop(nexus_can_handle) == HAL_OK) &&
                (HAL_FDCAN_Start(nexus_can_handle) == HAL_OK)) {
                nexus_can_stats.restarts++;
            }
            nexus_can_bus_off_since_ms = now_ms;
        }
    }
}

bool NexusCan_SetDataRate(NexusCanDataRate rate)
{
    NexusCanConfig cfg;
    NexusCanStats saved;
    FDCAN_HandleTypeDef *handle = nexus_can_handle;

    if (!nexus_can_ready || (rate >= NEXUS_CAN_DATA_RATE_COUNT)) {
        return false;
    }
    if (rate == nexus_can_cfg.data_rate) {
        return true;
    }

    cfg = nexus_can_cfg;
    cfg.data_rate = rate;
    saved = nexus_can_stats;

    if (HAL_FDCAN_Stop(handle) != HAL_OK) {
        return false;
    }
    if (!NexusCan_Init(handle, &cfg)) {
        return false;
    }

    nexus_can_stats = saved; /* NexusCan_Init cleared them */
    return true;
}

const NexusCanStats *NexusCan_Stats(void)
{
    return &nexus_can_stats;
}

uint32_t NexusCan_NominalBitrate(void)
{
    return NEXUS_CAN_NOMINAL_BITRATE;
}

uint32_t NexusCan_DataBitrate(void)
{
    return nexus_can_timing[nexus_can_cfg.data_rate].bitrate;
}

uint8_t NexusCan_TdcOffset(void)
{
    return nexus_can_timing[nexus_can_cfg.data_rate].tdc_offset;
}

/* ------------------------------------------------------------------ */
/* Loopback self-test                                                  */
/* ------------------------------------------------------------------ */

static bool nexus_can_echo_once(const NexusCanFrame *sent, uint32_t timeout_ms)
{
    uint32_t started = HAL_GetTick();
    NexusCanFrame got;

    if (!NexusCan_Send(sent)) {
        return false;
    }

    while ((HAL_GetTick() - started) < timeout_ms) {
        NexusCan_Service(HAL_GetTick());
        if (!NexusCan_Receive(&got)) {
            continue;
        }
        if ((got.id != sent->id) || (got.len != sent->len) ||
            (got.fd != sent->fd) || (got.brs != sent->brs)) {
            return false;
        }
        return memcmp(got.data, sent->data, sent->len) == 0;
    }
    return false; /* nothing came back */
}

bool NexusCan_LoopbackSelfTest(uint32_t timeout_ms)
{
    NexusCanFrame frame;
    NexusCanFrame drop;

    if (!nexus_can_ready) {
        return false;
    }

    while (NexusCan_Receive(&drop)) {
        /* start from an empty queue */
    }

    /* 1. A classic 8-byte frame: arbitration phase timing only. */
    memset(&frame, 0, sizeof(frame));
    frame.id  = nexus_can_cfg.filter_id_low;
    frame.len = 8u;
    for (uint8_t i = 0u; i < frame.len; i++) {
        frame.data[i] = (uint8_t)(0xA0u + i);
    }
    if (!nexus_can_echo_once(&frame, timeout_ms)) {
        return false;
    }

    /* 2. A 64-byte FD frame with BRS: this one also exercises the data
     * rate, the bit-rate switch and delay compensation. */
    memset(&frame, 0, sizeof(frame));
    frame.id  = nexus_can_cfg.filter_id_low;
    frame.len = 64u;
    frame.fd  = true;
    frame.brs = true;
    for (uint8_t i = 0u; i < frame.len; i++) {
        frame.data[i] = (uint8_t)(i ^ 0x5Au);
    }
    return nexus_can_echo_once(&frame, timeout_ms);
}
