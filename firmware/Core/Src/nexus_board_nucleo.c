/*
 * NUCLEO-G474RE support. Built only by the "Nucleo" CMake preset
 * (NEXUS_BOARD_NUCLEO); the drive build never includes this file.
 *
 * Differences from the drive board that the firmware must handle:
 *  - HSE crystal is 24 MHz (UM2505, X3), the drive's is 16 MHz.
 *    CubeMX's SystemClock_Config() is written for 16 MHz with PLLM /4.
 *    The linker wraps HAL_RCC_OscConfig() (-Wl,--wrap) so PLLM becomes /6
 *    here: 24 / 6 = 4 MHz into the PLL, the same as the drive, so SYSCLK
 *    stays 160 MHz and the FDCAN clock stays 80 MHz. HSE_VALUE is set to
 *    24 MHz by CMake so HAL_GetTick() and the UART baud rates are right.
 *  - The STM32G474RE (LQFP-64) has no port E and no PD8-PD10. Missing on
 *    the NUCLEO: SPI4 to the DRV8353 (PE12-PE14, nCS PD10), USART3_RX
 *    (PE15), ADC inputs on PE8/PE9/PE11/PD8, BT_STATUS2 (PD9).
 *    Writes to those pins do nothing. Steps that need them remap here.
 *  - LD2 (green, PA5, active high) shows the same heartbeat as D9, so the
 *    board can be tested without wiring an LED to PB6/PB7/PB9.
 */
#include "nexus_board_nucleo.h"

#include <stdbool.h>

#include "main.h"
#include "nexus_fault.h"
#include "nexus_status_led.h"

HAL_StatusTypeDef __real_HAL_RCC_OscConfig(RCC_OscInitTypeDef *osc);

HAL_StatusTypeDef __wrap_HAL_RCC_OscConfig(RCC_OscInitTypeDef *osc)
{
    if ((osc->PLL.PLLState == RCC_PLL_ON) &&
        (osc->PLL.PLLSource == RCC_PLLSOURCE_HSE) &&
        (osc->PLL.PLLM == RCC_PLLM_DIV4)) {
        osc->PLL.PLLM = RCC_PLLM_DIV6;
    }
    return __real_HAL_RCC_OscConfig(osc);
}

void NexusNucleo_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &gpio);
}

void NexusNucleo_PreparePwm(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();

    /*
     * Phase B low side. The drive uses PE10 (TIM1_CH2N, AF2), which does
     * not exist on the LQFP-64, so writes to it go nowhere and leg B
     * would look dead on a scope. PB0 carries the same TIM1_CH2N on AF6
     * and is free here (on the drive it is BRAKE_PWM, which the NUCLEO
     * build never uses).
     */
    gpio.Pin       = GPIO_PIN_0;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF6_TIM1;
    HAL_GPIO_Init(GPIOB, &gpio);

    /*
     * The break input. On the drive, nFAULT is held high by a 2 kOhm
     * pull-up to +3V; this board has nothing on PB12, so the pin would
     * float and break events would fire at random. The internal pull-up
     * (about 40 kOhm) is weak but enough on a bench, and it also makes
     * the pin testable: a jumper to ground must stop the bridge.
     */
    gpio.Pin       = GPIO_PIN_12;
    gpio.Mode      = GPIO_MODE_AF_OD;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF6_TIM1;
    HAL_GPIO_Init(GPIOB, &gpio);
}

void NexusNucleo_Update(uint32_t now_ms)
{
    bool on;

    switch (NexusFault_State()) {
    case NEXUS_DRIVE_FAULT:
        /* The fault number, blinked out. On a bare NUCLEO this is the
         * only sign there is: the RGB LED (PB6/PB7/PB9) is not wired. */
        on = NexusStatusLed_CodePattern((uint8_t)NexusFault_First(), now_ms);
        break;
    case NEXUS_DRIVE_CALIBRATING:
        on = (now_ms % 250U) < 125U;
        break;
    case NEXUS_DRIVE_READY:
    case NEXUS_DRIVE_RUNNING:
        on = (now_ms % 1000U) < 250U;
        break;
    case NEXUS_DRIVE_IDLE:
    default:
        /* 1 Hz: the clock, SysTick and the main loop are running. */
        on = (now_ms % 1000U) < 500U;
        break;
    }

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
