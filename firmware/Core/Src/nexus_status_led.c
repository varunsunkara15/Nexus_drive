#include "nexus_status_led.h"

#include "main.h"

/* One flash is 150 ms on, 250 ms off; then a 1.2 s gap before the
 * pattern repeats, long enough that the flashes are easy to count. */
#define LED_FLASH_MS 400u
#define LED_GAP_MS   1200u

bool NexusStatusLed_CodePattern(uint8_t code, uint32_t now_ms)
{
    uint32_t cycle;
    uint32_t t;

    if (code == 0u) {
        return (now_ms % 500u) < 250u; /* no code: an even blink */
    }

    cycle = ((uint32_t)code * LED_FLASH_MS) + LED_GAP_MS;
    t     = now_ms % cycle;
    if (t >= ((uint32_t)code * LED_FLASH_MS)) {
        return false; /* the gap */
    }
    return (t % LED_FLASH_MS) < 150u;
}

void NexusStatusLed_Update(uint32_t now_ms)
{
    const uint32_t channels = LED_R_Pin | LED_G_Pin | LED_B_Pin;
    uint32_t lit;

    switch (NexusFault_State()) {
    case NEXUS_DRIVE_IDLE:
        lit = LED_B_Pin;
        break;
    case NEXUS_DRIVE_CALIBRATING:
        lit = ((now_ms % 250U) < 125U) ? LED_B_Pin : 0U;
        break;
    case NEXUS_DRIVE_READY:
        lit = LED_G_Pin | LED_B_Pin;
        break;
    case NEXUS_DRIVE_RUNNING:
        lit = (now_ms % 1000U < 250U) ? LED_G_Pin : 0U;
        break;
    case NEXUS_DRIVE_FAULT:
    default:
        /* Count the flashes to read the fault number off the board. */
        lit = NexusStatusLed_CodePattern((uint8_t)NexusFault_First(), now_ms)
              ? LED_R_Pin : 0U;
        break;
    }

    /* PB6, PB7 and PB9 are open-drain; D9's common anode is on +5V.
     * Low sinks current (LED on); high releases the pin (LED off).
     * Never set these pins push-pull. Update all three in one GPIO write. */
    GPIOB->BSRR = (channels & ~lit) | (lit << 16);
}

void NexusStatusLed_Panic(void)
{
    const uint32_t channels = LED_R_Pin | LED_G_Pin | LED_B_Pin;
    /* SysTick is dead here, so time is counted in loop passes. At
     * 160 MHz this is roughly a millisecond per step. */
    uint32_t pseudo_ms = 0u;

    for (;;) {
        bool on = NexusStatusLed_CodePattern((uint8_t)NEXUS_FAULT_INTERNAL, pseudo_ms);
        uint32_t lit = on ? LED_R_Pin : 0U;

        GPIOB->BSRR = (channels & ~lit) | (lit << 16);

        for (volatile uint32_t spin = 0u; spin < 16000u; spin++) {
        }
        pseudo_ms++;
    }
}
