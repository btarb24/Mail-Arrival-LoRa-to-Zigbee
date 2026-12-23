/* Wio-E5 mini flash test: blinks the onboard red LED (PB5, active low)
   in a pattern of 3 quick flashes then a 1 s pause. Bare metal, no HAL.
   Runs on the reset clock (MSI 4 MHz). */
#include <stdint.h>

#define RCC_AHB2ENR   (*(volatile uint32_t *)(0x58000000UL + 0x04C))
#define GPIOB_MODER   (*(volatile uint32_t *)(0x48000400UL + 0x00))
#define GPIOB_BSRR    (*(volatile uint32_t *)(0x48000400UL + 0x18))

static void delay(volatile uint32_t n) { while (n--) { __asm__ volatile ("nop"); } }

int main(void) {
    RCC_AHB2ENR |= (1u << 1);                 /* GPIOB clock on */
    (void)RCC_AHB2ENR;
    GPIOB_MODER = (GPIOB_MODER & ~(3u << 10)) | (1u << 10);  /* PB5 output */
    for (;;) {
        for (int i = 0; i < 3; i++) {
            GPIOB_BSRR = (1u << (5 + 16));    /* PB5 low  = LED on  */
            delay(60000);
            GPIOB_BSRR = (1u << 5);           /* PB5 high = LED off */
            delay(120000);
        }
        delay(600000);
    }
}

extern uint32_t _estack;
void Reset_Handler(void) { main(); for (;;) {} }
void Default_Handler(void) { for (;;) {} }

__attribute__((section(".isr_vector"), used))
const void *vectors[16] = {
    &_estack, Reset_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, 0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
};
