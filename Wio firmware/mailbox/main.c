/* Package hut firmware for the Wio-E5 mini: hardware side (clock, sleep, pins, ADC,
   watchdog, USB serial console, stored key). The behaviour itself is in app.c.

   Pins (docs/DESIGN.md):
     PC0 Rx1  mail collected button    PC1 Tx1  mail door reed
     PA3 Rx2  packages collected       PA2 Tx2  package door reed
     PB14 MISO wake button             PB9 NSS  USB detect
     PB4 A4   battery / 2              PB3 A3   buzzer
     PA9 D9   yellow LED               PB10 D10 green LED     PB13 SCK camera LED
     PB6/PB7  serial, to the USB chip  PA4/PA5  antenna switch (radio.c) */
#include "stm32wlxx_hal.h"
#include "stm32wlxx_ll_adc.h"
#include "app.h"
#include "radio.h"
#include "cmac.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SLEEP   SEC(16)                 /* the watchdog bites after about 32 s */
#define STORE_PAGE  127u
#define STORE_ADDR  (FLASH_BASE + STORE_PAGE * FLASH_PAGE_SIZE)
#define STORE_MAGIC 0x31544B42u
#define GAIN_ONE    10000u
#define N_TEMP      64                      /* readings to average for the temperature */

typedef struct { uint32_t magic, gain; uint8_t key[16]; uint32_t sum, inv; } store_t;   /* 32 bytes */

static retained_t retained __attribute__((section(".RAM2_region")));
static volatile bool event;
static bool usb, lse_ok;
static uint32_t rnd;
static volatile char line[80];
static volatile uint8_t line_len;
static volatile bool line_ready;

/* ---- interrupts: they only wake the main loop ---- */

void SysTick_Handler(void) { HAL_IncTick(); }
static void exti(void) { EXTI->PR1 = EXTI->PR1; event = true; }
void EXTI0_IRQHandler(void) { exti(); }
void EXTI1_IRQHandler(void) { exti(); }
void EXTI2_IRQHandler(void) { exti(); }
void EXTI3_IRQHandler(void) { exti(); }
void EXTI9_5_IRQHandler(void) { exti(); }
void EXTI15_10_IRQHandler(void) { exti(); }
void RTC_WKUP_IRQHandler(void) { RTC->SCR = RTC_SCR_CWUTF; event = true; }
void USART1_IRQHandler(void) {
    if (USART1->ISR & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
    if (USART1->ISR & USART_ISR_RXNE_RXFNE) {
        char c = (char)USART1->RDR;
        if (line_ready) return;
        if (c == '\r' || c == '\n') { if (line_len) { line[line_len] = 0; line_ready = true; event = true; } }
        else if (line_len < sizeof line - 1) line[line_len++] = c;
    }
}

/* ---- time: the RTC free-runs in binary mode at 1024 Hz, also in Stop2 ---- */

uint32_t plat_now(void) {
    uint32_t a, b = RTC->SSR;
    do { a = b; b = RTC->SSR; } while (a != b);
    return ~a;                              /* it counts down from 0xFFFFFFFF */
}

static void rtc_unlock(bool on) { if (on) { RTC->WPR = 0xCA; RTC->WPR = 0x53; } else RTC->WPR = 0xFF; }

static void rtc_init(void) {
    HAL_PWR_EnableBkUpAccess();
    __HAL_RCC_BACKUPRESET_FORCE();
    __HAL_RCC_BACKUPRESET_RELEASE();
    __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);
    __HAL_RCC_LSE_CONFIG(RCC_LSE_ON);
    uint32_t t = HAL_GetTick();
    while (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSERDY) && HAL_GetTick() - t < 3000) {}
    lse_ok = __HAL_RCC_GET_FLAG(RCC_FLAG_LSERDY);
    if (!lse_ok) {                          /* no crystal: the internal one is a few % off but works */
        __HAL_RCC_LSE_CONFIG(RCC_LSE_OFF);
        __HAL_RCC_LSI_ENABLE();
        while (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY)) {}
    }
    __HAL_RCC_RTC_CONFIG(lse_ok ? RCC_RTCCLKSOURCE_LSE : RCC_RTCCLKSOURCE_LSI);
    __HAL_RCC_RTC_ENABLE();
    __HAL_RCC_RTCAPB_CLK_ENABLE();
    rtc_unlock(true);
    RTC->ICSR |= RTC_ICSR_INIT;
    while (!(RTC->ICSR & RTC_ICSR_INITF)) {}
    RTC->PRER = (31u << RTC_PRER_PREDIV_A_Pos) | 0x7FFF;
    RTC->ICSR = (RTC->ICSR & ~RTC_ICSR_BIN) | RTC_ICSR_BIN_0;
    RTC->CR = RTC_CR_BYPSHAD;
    RTC->ICSR &= ~RTC_ICSR_INIT;
    rtc_unlock(false);
    __HAL_RTC_WAKEUPTIMER_EXTI_ENABLE_IT();
    HAL_NVIC_EnableIRQ(RTC_WKUP_IRQn);
}

/* Sleep until tick t, or until any interrupt. */
static void sleep_until(uint32_t t, bool deep) {
    int32_t d = (int32_t)(t - plat_now());
    if (d <= 0) return;
    if (d > (int32_t)MAX_SLEEP) d = MAX_SLEEP;
    rtc_unlock(true);
    RTC->CR &= ~(RTC_CR_WUTE | RTC_CR_WUTIE);
    while (!(RTC->ICSR & RTC_ICSR_WUTWF)) {}
    RTC->SCR = RTC_SCR_CWUTF;
    RTC->WUTR = (uint32_t)d * 2 - 1;        /* RTC clock / 16 = 2048 Hz */
    RTC->CR = (RTC->CR & ~RTC_CR_WUCKSEL) | RTC_CR_WUTIE | RTC_CR_WUTE;
    rtc_unlock(false);
    HAL_SuspendTick();
    __disable_irq();                        /* a pending interrupt still ends WFI, so none is missed */
    if (!event && !radio_irq_pending()) {
        if (deep) HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);
        else __WFI();
    }
    event = false;
    __enable_irq();
    HAL_ResumeTick();
}

static void watchdog_start(void) {          /* cannot be stopped again, on purpose */
    __HAL_DBGMCU_FREEZE_IWDG();             /* except while a debugger halts the chip */
    IWDG->KR = 0xCCCC;
    IWDG->KR = 0x5555;
    IWDG->PR = 6;                           /* /256 */
    IWDG->RLR = 4095;
    while (IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) {}
    IWDG->KR = 0xAAAA;
}

/* ---- pins ---- */

static void pin(GPIO_TypeDef *port, uint32_t pins, uint32_t mode, uint32_t pull) {
    GPIO_InitTypeDef g = {.Pin = pins, .Mode = mode, .Pull = pull, .Speed = GPIO_SPEED_FREQ_LOW};
    HAL_GPIO_Init(port, &g);
}

static void pins_init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_GPIOC_CLK_ENABLE(); __HAL_RCC_GPIOH_CLK_ENABLE();
    pin(GPIOA, GPIO_PIN_All & ~(GPIO_PIN_13 | GPIO_PIN_14), GPIO_MODE_ANALOG, GPIO_NOPULL);    /* keep SWD */
    pin(GPIOB, GPIO_PIN_All, GPIO_MODE_ANALOG, GPIO_NOPULL);
    pin(GPIOC, GPIO_PIN_All & ~(GPIO_PIN_14 | GPIO_PIN_15), GPIO_MODE_ANALOG, GPIO_NOPULL);    /* keep the crystal */
    pin(GPIOH, GPIO_PIN_3, GPIO_MODE_ANALOG, GPIO_NOPULL);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3 | GPIO_PIN_10 | GPIO_PIN_13, GPIO_PIN_RESET);
    pin(GPIOA, GPIO_PIN_9, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
    pin(GPIOB, GPIO_PIN_3 | GPIO_PIN_10 | GPIO_PIN_13, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
    pin(GPIOC, GPIO_PIN_0 | GPIO_PIN_1, GPIO_MODE_IT_RISING_FALLING, GPIO_NOPULL);
    pin(GPIOA, GPIO_PIN_2 | GPIO_PIN_3, GPIO_MODE_IT_RISING_FALLING, GPIO_NOPULL);
    pin(GPIOB, GPIO_PIN_9, GPIO_MODE_IT_RISING_FALLING, GPIO_NOPULL);
    pin(GPIOB, GPIO_PIN_14, GPIO_MODE_IT_RISING_FALLING, GPIO_PULLUP);
    static const IRQn_Type irqs[] = {EXTI0_IRQn, EXTI1_IRQn, EXTI2_IRQn, EXTI3_IRQn, EXTI9_5_IRQn, EXTI15_10_IRQn};
    for (unsigned i = 0; i < sizeof irqs / sizeof *irqs; i++) HAL_NVIC_EnableIRQ(irqs[i]);
}

uint8_t plat_inputs(void) {
    uint32_t a = GPIOA->IDR, b = GPIOB->IDR, c = GPIOC->IDR;
    return (c & GPIO_PIN_1 ? IN_MAIL_OPEN : 0) | (a & GPIO_PIN_2 ? IN_PKG_OPEN : 0) |      /* reed open = door open */
           (c & GPIO_PIN_0 ? 0 : IN_MAIL_BTN) | (a & GPIO_PIN_3 ? 0 : IN_PKG_BTN) |        /* pressed = low */
           (b & GPIO_PIN_14 ? 0 : IN_WAKE_BTN);
}

void plat_leds(bool y, bool g, bool cam) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, y ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, cam ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
void plat_buzzer(bool on) { HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, on ? GPIO_PIN_SET : GPIO_PIN_RESET); }

uint32_t plat_random(void) {
    if (!rnd) rnd = HAL_GetUIDw0() ^ HAL_GetUIDw1() ^ 0x9E3779B9u;
    rnd ^= RTC->SSR;
    rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5;
    return rnd;
}

/* ---- stored key and battery calibration (last flash page, kept when reflashing) ---- */

static const store_t *stored(void) {
    const store_t *s = (const store_t *)STORE_ADDR;
    uint32_t sum = s->magic + s->gain;
    if (s->magic != STORE_MAGIC) return NULL;
    for (int i = 0; i < 16; i++) sum = sum * 31 + s->key[i];
    return s->sum == sum && s->inv == ~sum ? s : NULL;
}

static bool store(const uint8_t key[16], uint32_t gain) {
    store_t s = {.magic = STORE_MAGIC, .gain = gain};
    memcpy(s.key, key, 16);
    s.sum = s.magic + s.gain;
    for (int i = 0; i < 16; i++) s.sum = s.sum * 31 + s.key[i];
    s.inv = ~s.sum;
    FLASH_EraseInitTypeDef e = {.TypeErase = FLASH_TYPEERASE_PAGES, .Page = STORE_PAGE, .NbPages = 1};
    uint32_t bad;
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);  /* some can be set after a reset and block the erase */
    bool ok = HAL_FLASHEx_Erase(&e, &bad) == HAL_OK;
    for (unsigned i = 0; ok && i < sizeof s; i += 8) {
        uint64_t d;
        memcpy(&d, (const uint8_t *)&s + i, 8);
        ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, STORE_ADDR + i, d) == HAL_OK;
    }
    HAL_FLASH_Lock();
    return ok && stored();
}

/* ---- battery and temperature ---- */

static uint32_t adc_sum(uint32_t ch, int n) {
    uint32_t sum = 0;
    LL_ADC_ClearFlag_CCRDY(ADC);
    LL_ADC_REG_SetSequencerChannels(ADC, ch);
    while (!LL_ADC_IsActiveFlag_CCRDY(ADC)) {}
    for (int i = 0; i <= n; i++) {
        LL_ADC_ClearFlag_EOC(ADC);
        LL_ADC_REG_StartConversion(ADC);
        while (!LL_ADC_IsActiveFlag_EOC(ADC)) {}
        uint32_t v = LL_ADC_REG_ReadConversionData12(ADC);
        if (i) sum += v;                    /* skip the first, it may be settling */
    }
    return sum;
}

/* ts and ref are sums of the same number of readings, cal1 and cal2 the factory readings at
   30 and 130 °C. All three calibrations were done at 3.3 V, so the supply voltage cancels out. */
static int16_t temp_c10(uint32_t ts, uint32_t ref, int32_t ref_cal, int32_t cal1, int32_t cal2) {
    if (!ref || cal1 == cal2) return 0;
    int64_t num = ((int64_t)ts * ref_cal - (int64_t)ref * cal1) * (10 * (TEMPSENSOR_CAL2_TEMP - TEMPSENSOR_CAL1_TEMP));
    int64_t t = num / ((int64_t)ref * (cal2 - cal1)) + 10 * TEMPSENSOR_CAL1_TEMP;
    return (int16_t)(t < -1280 ? -1280 : t > 1279 ? 1279 : t);
}

static uint32_t battery_raw_mv(int16_t *temp) {
    __HAL_RCC_ADC_CLK_ENABLE();
    LL_ADC_SetClock(ADC, LL_ADC_CLOCK_SYNC_PCLK_DIV1);
    LL_ADC_SetCommonPathInternalCh(ADC_COMMON, LL_ADC_PATH_INTERNAL_VREFINT | LL_ADC_PATH_INTERNAL_TEMPSENSOR);
    LL_ADC_REG_SetSequencerConfigurable(ADC, LL_ADC_REG_SEQ_FIXED);
    LL_ADC_SetSamplingTimeCommonChannels(ADC, LL_ADC_SAMPLINGTIME_COMMON_1, LL_ADC_SAMPLINGTIME_160CYCLES_5);
    LL_ADC_EnableInternalRegulator(ADC);
    HAL_Delay(2);
    LL_ADC_StartCalibration(ADC);
    while (LL_ADC_IsCalibrationOnGoing(ADC)) {}
    HAL_Delay(1);
    LL_ADC_ClearFlag_ADRDY(ADC);
    LL_ADC_Enable(ADC);
    while (!LL_ADC_IsActiveFlag_ADRDY(ADC)) {}
    /* One ADC step is about 0.3 °C, so the temperature needs the average of many readings. */
    uint32_t refs = adc_sum(LL_ADC_CHANNEL_VREFINT, N_TEMP), ts = adc_sum(LL_ADC_CHANNEL_TEMPSENSOR, N_TEMP);
    uint32_t bat = adc_sum(LL_ADC_CHANNEL_3, 8) / 8, ref = refs / N_TEMP;
    LL_ADC_Disable(ADC);
    while (LL_ADC_IsEnabled(ADC)) {}
    LL_ADC_DisableInternalRegulator(ADC);
    LL_ADC_SetCommonPathInternalCh(ADC_COMMON, LL_ADC_PATH_INTERNAL_NONE);
    __HAL_RCC_ADC_CLK_DISABLE();
    if (!ref) ref = 1;
    uint32_t vdda = __LL_ADC_CALC_VREFANALOG_VOLTAGE(ref, LL_ADC_RESOLUTION_12B);
    if (temp) *temp = temp_c10(ts, refs, *VREFINT_CAL_ADDR, *TEMPSENSOR_CAL1_ADDR, *TEMPSENSOR_CAL2_ADDR);
    return bat * vdda * 2 / 4095;
}

void plat_measure(uint16_t *mv, int16_t *temp) {
    const store_t *s = stored();
    *mv = (uint16_t)(battery_raw_mv(temp) * (s ? s->gain : GAIN_ONE) / GAIN_ONE);
}

/* ---- serial console, only while USB is plugged in ---- */

static void put(const char *s) {
    for (; *s; s++) {
        while (!(USART1->ISR & USART_ISR_TXE_TXFNF)) {}
        USART1->TDR = (uint8_t)*s;
    }
}

void plat_log(const char *fmt, ...) {
    if (!usb) return;
    char b[180];
    uint32_t t = plat_now();
    snprintf(b, sizeof b, "[%lu.%02lu] ", (unsigned long)(t / 1024), (unsigned long)(t % 1024 * 100 / 1024));
    put(b);
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    put(b);
    put("\r\n");
}

static void usb_changed(bool on) {
    if (on) {
        __HAL_RCC_HSI_ENABLE();             /* accurate enough for 115200 baud, unlike the 4 MHz clock */
        while (!__HAL_RCC_GET_FLAG(RCC_FLAG_HSIRDY)) {}
        __HAL_RCC_USART1_CONFIG(RCC_USART1CLKSOURCE_HSI);
        __HAL_RCC_USART1_CLK_ENABLE();
        GPIO_InitTypeDef g = {.Pin = GPIO_PIN_6 | GPIO_PIN_7, .Mode = GPIO_MODE_AF_PP, .Pull = GPIO_PULLUP,
                              .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = GPIO_AF7_USART1};
        HAL_GPIO_Init(GPIOB, &g);
        USART1->CR1 = 0;
        USART1->BRR = (16000000u + 57600u) / 115200u;
        USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE;
        line_len = 0; line_ready = false;
        HAL_NVIC_EnableIRQ(USART1_IRQn);
        usb = true;
        plat_log("--- package hut, USB connected. Type help ---");
        app_status();
    } else {
        usb = false;
        HAL_NVIC_DisableIRQ(USART1_IRQn);
        USART1->CR1 = 0;
        __HAL_RCC_USART1_CLK_DISABLE();
        pin(GPIOB, GPIO_PIN_6 | GPIO_PIN_7, GPIO_MODE_ANALOG, GPIO_NOPULL);
        __HAL_RCC_HSI_DISABLE();
    }
}

static int hex(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static void restart(void) { HAL_Delay(50); NVIC_SystemReset(); }

static void console(char *s) {
    const store_t *st = stored();
    if (!strcmp(s, "status")) {
        app_status();
        if (st) {                           /* lets you compare keys without showing them */
            uint8_t m[16];
            aes_cmac(st->key, (const uint8_t *)"check", 5, m);
            plat_log("key check %02X%02X, clock %s", m[0], m[1], lse_ok ? "crystal" : "INTERNAL (crystal failed)");
        }
    } else if (!strncmp(s, "key ", 4)) {
        uint8_t k[16];
        const char *p = s + 4;
        int n = 0;
        while (n < 32 && hex(p[n]) >= 0) { k[n / 2] = (uint8_t)(n & 1 ? k[n / 2] | hex(p[n]) : hex(p[n]) << 4); n++; }
        if (n != 32 || p[32]) { plat_log("the key must be exactly 32 hex digits"); return; }
        if (!store(k, st ? st->gain : GAIN_ONE)) { plat_log("could not save the key"); return; }
        plat_log("key saved, restarting");
        restart();
    } else if (!strncmp(s, "battery ", 8)) {
        uint32_t want = strtoul(s + 8, NULL, 10), raw = battery_raw_mv(NULL);
        if (!st) { plat_log("set the key first"); return; }
        if (!raw || want < 2000 || want > 4500 || want * 10 < raw * 9 || want * 10 > raw * 11) {
            plat_log("refused: I read %lu mV, give your meter's reading in mV", (unsigned long)raw);
            return;
        }
        uint8_t k[16];
        memcpy(k, st->key, 16);
        plat_log(store(k, want * GAIN_ONE / raw) ? "calibrated" : "could not save");
        app_status();
    } else if (!strncmp(s, "buzz ", 5) && s[5] >= '0' && s[5] <= '7') {
        app_test_buzzer((uint8_t)(s[5] - '0'));
    } else if (!strcmp(s, "restart")) {
        restart();
    } else {
        plat_log("status | key <32 hex digits> | battery <meter reading in mV> | buzz <0-7> | restart");
    }
}

/* ---- main ---- */

int main(void) {
    HAL_Init();                             /* 4 MHz MSI, 1 ms SysTick */
    uint32_t cause = RCC->CSR;
    __HAL_RCC_CLEAR_RESET_FLAGS();
    HAL_DBGMCU_DisableDBGStopMode();
    pins_init();
    watchdog_start();
    rtc_init();                             /* up to 3 s if the crystal is slow */
    radio_boot();
    IWDG->KR = 0xAAAA;
    HAL_Delay(1000);                        /* the 10 M / 10 nF inputs need time to charge */
    if (GPIOB->IDR & GPIO_PIN_9) usb_changed(true);
    plat_log("firmware %s, reset cause 0x%02lX%s", FW_VERSION, (unsigned long)(cause >> 24),
             cause & RCC_CSR_IWDGRSTF ? " (watchdog)" : "");
    const store_t *s = stored();
    app_init(&retained, s ? s->key : NULL);
    app_status();
    for (;;) {
        IWDG->KR = 0xAAAA;
        bool u = GPIOB->IDR & GPIO_PIN_9;
        if (u != usb) usb_changed(u);
        if (line_ready) { console((char *)line); line_len = 0; line_ready = false; }
        if (radio_irq_pending()) radio_service();
        uint32_t next = app_poll();
        sleep_until(next, !usb && !app_radio_busy());
    }
}
