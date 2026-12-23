/* Wio-E5 mini sleep-current test.
   Blinks the red LED 3 times (so you know it booted), puts the LoRa radio
   to sleep, sets every pin to analog, then enters Stop2 forever.
   Expected battery current after the board mod: about 1-2 uA.
   To reflash: hold RESET, click Connect in CubeProgrammer, release. */
#include "stm32wlxx_hal.h"

SUBGHZ_HandleTypeDef hsubghz;

void HAL_SUBGHZ_MspInit(SUBGHZ_HandleTypeDef *h) { (void)h; __HAL_RCC_SUBGHZSPI_CLK_ENABLE(); }
void SysTick_Handler(void) { HAL_IncTick(); }

static void blink3(void) {
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    g.Pin = GPIO_PIN_5; g.Mode = GPIO_MODE_OUTPUT_PP; g.Pull = GPIO_NOPULL; g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);           /* LED off (active low) */
    HAL_GPIO_Init(GPIOB, &g);
    for (int i = 0; i < 3; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET); HAL_Delay(150);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);   HAL_Delay(250);
    }
}

static void all_pins_analog(void) {
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_GPIOC_CLK_ENABLE(); __HAL_RCC_GPIOH_CLK_ENABLE();
    g.Mode = GPIO_MODE_ANALOG; g.Pull = GPIO_NOPULL; g.Pin = GPIO_PIN_All;
    HAL_GPIO_Init(GPIOA, &g);   /* includes PA13/PA14: SWD is off until next reset */
    HAL_GPIO_Init(GPIOB, &g);
    HAL_GPIO_Init(GPIOC, &g);
    g.Pin = GPIO_PIN_3; HAL_GPIO_Init(GPIOH, &g);
    __HAL_RCC_GPIOA_CLK_DISABLE(); __HAL_RCC_GPIOB_CLK_DISABLE(); __HAL_RCC_GPIOC_CLK_DISABLE(); __HAL_RCC_GPIOH_CLK_DISABLE();
}

int main(void) {
    HAL_Init();                       /* MSI 4 MHz, SysTick 1 ms */
    blink3();
    HAL_Delay(2000);                  /* 2 s window where SWD still works without the RESET trick */

    hsubghz.Init.BaudratePrescaler = SUBGHZSPI_BAUDRATEPRESCALER_4;
    if (HAL_SUBGHZ_Init(&hsubghz) == HAL_OK) {
        uint8_t cfg = 0x00;           /* cold start, RTC wake off */
        HAL_SUBGHZ_ExecSetCmd(&hsubghz, RADIO_SET_SLEEP, &cfg, 1);
    }
    HAL_Delay(2);
    __HAL_RCC_SUBGHZSPI_CLK_DISABLE();

    HAL_DBGMCU_DisableDBGStopMode();
    all_pins_analog();
    HAL_SuspendTick();
    for (;;) {
        HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);
    }
}
