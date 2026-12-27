/* LoRa radio (the STM32WL's built-in SX126x) for the Wio-E5 module.
   Settings match the house Wio's AT command:
     AT+TEST=RFCFG,915,SFx,125,12,15,pwr,ON,OFF,OFF
   Module facts, from Seeed's own board files: antenna switch on PA4/PA5, high-power
   output only, 1.7 V TCXO supplied by the radio, DC/DC converter fitted. */
#include "stm32wlxx_hal.h"
#include "radio.h"
#include "app.h"

#define FREQ_HZ        915000000ull
#define PREAMBLE       12
#define DOWNLINK_MAX   32

#define IRQ_TX_DONE    0x0001
#define IRQ_RX_DONE    0x0002
#define IRQ_PREAMBLE   0x0004
#define IRQ_HEADER_OK  0x0010
#define IRQ_HEADER_ERR 0x0020
#define IRQ_CRC_ERR    0x0040
#define IRQ_TIMEOUT    0x0200

#define REG_SYNCWORD   0x0740
#define REG_IQ_POL     0x0736
#define REG_TX_MOD     0x0889
#define REG_RX_GAIN    0x08AC
#define REG_TX_CLAMP   0x08D8
#define REG_OCP        0x08E7
#define REG_XTA_TRIM   0x0911

static SUBGHZ_HandleTypeDef hs;
static volatile bool irq;
static bool awake, fault;
static uint8_t cur_sf;

void HAL_SUBGHZ_MspInit(SUBGHZ_HandleTypeDef *h) { (void)h; __HAL_RCC_SUBGHZSPI_CLK_ENABLE(); }

/* The request line stays high until the flags are cleared over SPI, so mask it here
   and let radio_service() do that. */
void SUBGHZ_Radio_IRQHandler(void) { HAL_NVIC_DisableIRQ(SUBGHZ_Radio_IRQn); irq = true; }
bool radio_irq_pending(void) { return irq; }

static void cmd(SUBGHZ_RadioSetCmd_t c, const uint8_t *b, uint16_t n) {
    if (HAL_SUBGHZ_ExecSetCmd(&hs, c, (uint8_t *)b, n) != HAL_OK) fault = true;
}
#define CMD(c, ...) do { const uint8_t b_[] = {__VA_ARGS__}; cmd(c, b_, sizeof b_); } while (0)
static void wreg(uint16_t a, uint8_t v) { if (HAL_SUBGHZ_WriteRegisters(&hs, a, &v, 1) != HAL_OK) fault = true; }
static uint8_t rreg(uint16_t a) { uint8_t v = 0; if (HAL_SUBGHZ_ReadRegisters(&hs, a, &v, 1) != HAL_OK) fault = true; return v; }

static void rf_switch(bool rx, bool tx) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, rx ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, tx ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void clear_irqs(void) {
    CMD(RADIO_CLR_IRQSTATUS, 0x03, 0xFF);
    irq = false;
    HAL_NVIC_ClearPendingIRQ(SUBGHZ_Radio_IRQn);
    HAL_NVIC_EnableIRQ(SUBGHZ_Radio_IRQn);
}

static void hard_reset(void) {              /* a radio stuck busy recovers from this */
    HAL_NVIC_DisableIRQ(SUBGHZ_Radio_IRQn);
    __HAL_RCC_SUBGHZ_RADIO_FORCE_RESET();
    HAL_Delay(1);
    __HAL_RCC_SUBGHZ_RADIO_RELEASE_RESET();
    __HAL_RCC_SUBGHZSPI_CLK_ENABLE();
    hs.State = HAL_SUBGHZ_STATE_RESET;
    hs.Init.BaudratePrescaler = SUBGHZSPI_BAUDRATEPRESCALER_4;
    fault = HAL_SUBGHZ_Init(&hs) != HAL_OK;
    HAL_NVIC_SetPriority(SUBGHZ_Radio_IRQn, 1, 0);
}

static void wake(void) {
    __HAL_RCC_SUBGHZSPI_CLK_ENABLE();
    if (fault) hard_reset();
    CMD(RADIO_SET_STANDBY, 0x00);
    CMD(RADIO_SET_TCXOMODE, 0x01, 0x00, 0x02, 0x80);    /* 1.7 V, 10 ms to start */
    wreg(REG_XTA_TRIM, 0x00);
    CMD(RADIO_CLR_ERROR, 0x00, 0x00);
    CMD(RADIO_CALIBRATE, 0x7F);
    CMD(RADIO_SET_REGULATORMODE, 0x01);                 /* DC/DC */
    CMD(RADIO_CALIBRATEIMAGE, 0xE1, 0xE9);              /* 902-928 MHz */
    CMD(RADIO_SET_PACKETTYPE, 0x01);                    /* LoRa */
    uint32_t f = (uint32_t)((FREQ_HZ << 25) / 32000000u);
    CMD(RADIO_SET_RFFREQUENCY, (uint8_t)(f >> 24), (uint8_t)(f >> 16), (uint8_t)(f >> 8), (uint8_t)f);
    CMD(RADIO_SET_BUFFERBASEADDRESS, 0x00, 0x00);
    wreg(REG_SYNCWORD, 0x14);                           /* private network */
    wreg(REG_SYNCWORD + 1, 0x24);
    wreg(REG_IQ_POL, rreg(REG_IQ_POL) | 0x04);          /* SX126x workaround, normal IQ */
    wreg(REG_TX_MOD, rreg(REG_TX_MOD) | 0x04);          /* SX126x workaround, not 500 kHz */
    wreg(REG_TX_CLAMP, rreg(REG_TX_CLAMP) | 0x1E);      /* SX126x workaround, antenna mismatch */
    CMD(RADIO_SET_PACONFIG, 0x04, 0x07, 0x00, 0x01);
    wreg(REG_OCP, 0x38);                                /* 140 mA limit */
    CMD(RADIO_CFG_DIOIRQ, 0x02, 0x77, 0x02, 0x77, 0, 0, 0, 0);
    awake = true;
}

static void packet_params(uint8_t len) { CMD(RADIO_SET_PACKETPARAMS, 0, PREAMBLE, 0, len, 1, 0); }

bool plat_radio_send(const uint8_t *buf, uint8_t len, uint8_t sf, int8_t dbm) {
    if (!awake || fault) wake();
    else CMD(RADIO_SET_STANDBY, 0x00);
    cur_sf = sf;
    CMD(RADIO_SET_MODULATIONPARAMS, sf, 0x04, 0x01, sf >= 11);
    packet_params(len);
    CMD(RADIO_SET_TXPARAMS, (uint8_t)dbm, 0x04);        /* 200 us ramp */
    if (HAL_SUBGHZ_WriteBuffer(&hs, 0, (uint8_t *)buf, len) != HAL_OK) fault = true;
    clear_irqs();
    rf_switch(false, true);
    if (!fault) CMD(RADIO_SET_TX, 0, 0, 0);             /* the app watches for a missing "done" */
    if (fault) rf_switch(false, false);
    return !fault;
}

void plat_radio_listen(void) {
    packet_params(DOWNLINK_MAX);
    wreg(REG_RX_GAIN, 0x96);                            /* boosted sensitivity */
    clear_irqs();
    rf_switch(true, false);
    CMD(RADIO_SET_RX, 0xFF, 0xFF, 0xFF);                /* until told to stop */
}

void plat_radio_sleep(void) {
    HAL_NVIC_DisableIRQ(SUBGHZ_Radio_IRQn);
    irq = false;
    rf_switch(false, false);
    if (fault) hard_reset();                            /* one clean retry, then sleep it */
    if (awake || fault) CMD(RADIO_SET_STANDBY, 0x00);
    CMD(RADIO_SET_SLEEP, 0x00);
    HAL_Delay(1);                                       /* it needs 500 us before the clock may stop */
    __HAL_RCC_SUBGHZSPI_CLK_DISABLE();
    awake = false;
}

void radio_boot(void) {
    GPIO_InitTypeDef g = {.Pin = GPIO_PIN_4 | GPIO_PIN_5, .Mode = GPIO_MODE_OUTPUT_PP, .Pull = GPIO_NOPULL, .Speed = GPIO_SPEED_FREQ_LOW};
    rf_switch(false, false);
    HAL_GPIO_Init(GPIOA, &g);
    hard_reset();
    plat_radio_sleep();
}

void radio_service(void) {
    uint8_t st[2] = {0}, info[2] = {0}, ps[3] = {0}, buf[DOWNLINK_MAX];
    if (HAL_SUBGHZ_ExecGetCmd(&hs, RADIO_GET_IRQSTATUS, st, 2) != HAL_OK) { fault = true; irq = false; app_on_tx_fail(); return; }
    uint16_t f = (uint16_t)(st[0] << 8 | st[1]);
    clear_irqs();
    if (f & IRQ_TX_DONE) { rf_switch(false, false); app_on_tx_done(); return; }
    if ((f & IRQ_RX_DONE) && !(f & (IRQ_CRC_ERR | IRQ_HEADER_ERR))) {
        HAL_SUBGHZ_ExecGetCmd(&hs, RADIO_GET_RXBUFFERSTATUS, info, 2);
        HAL_SUBGHZ_ExecGetCmd(&hs, RADIO_GET_PACKETSTATUS, ps, 3);
        if (info[0] && info[0] <= DOWNLINK_MAX && HAL_SUBGHZ_ReadBuffer(&hs, info[1], buf, info[0]) == HAL_OK)
            app_on_rx(buf, info[0], -(int16_t)(ps[0] / 2), (int8_t)ps[1]);
        return;
    }
    if (f & IRQ_CRC_ERR) plat_log("damaged packet");
    else if (f & (IRQ_PREAMBLE | IRQ_HEADER_OK)) app_on_rx_activity(f & IRQ_HEADER_OK);
}
