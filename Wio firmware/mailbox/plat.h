/* What the app needs from the hardware. main.c and radio.c implement it on the Wio;
   test/sim.c implements it on a PC. Time is in ticks of 1/1024 s and wraps after 48 days. */
#ifndef PLAT_H
#define PLAT_H
#include <stdint.h>
#include <stdbool.h>

#define MS(x)  ((uint32_t)(((uint64_t)(x) * 1024u) / 1000u))
#define SEC(x) ((uint32_t)(x) * 1024u)
#define MIN(x) SEC((uint32_t)(x) * 60u)
#define HOUR(x) MIN((uint32_t)(x) * 60u)

/* plat_inputs() bits: 1 = door open / button pressed */
enum { IN_MAIL_OPEN = 1, IN_PKG_OPEN = 2, IN_MAIL_BTN = 4, IN_PKG_BTN = 8, IN_WAKE_BTN = 16 };
#define IN_COUNT 5

uint32_t plat_now(void);
uint8_t  plat_inputs(void);
void     plat_leds(bool yellow, bool green, bool camera);
void     plat_buzzer(bool on);
void     plat_measure(uint16_t *batt_mv, int16_t *temp_c10);   /* mV, and 0.1 °C */
uint32_t plat_random(void);
void     plat_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Radio. send() returns at once; the result comes back through app_on_tx_done().
   After a send the app calls listen() or sleep(). */
bool     plat_radio_send(const uint8_t *buf, uint8_t len, uint8_t sf, int8_t dbm);
void     plat_radio_listen(void);
void     plat_radio_sleep(void);
#endif
