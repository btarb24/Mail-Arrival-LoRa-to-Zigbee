#include "app.h"
#include "hut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

const uint8_t KEY[16] = {0x2b,0x7e,0x15,0x16,0x28,0xae,0xd2,0xa6,0xab,0xf7,0x15,0x88,0x09,0xcf,0x4f,0x3c};
uint32_t now_ms;
uint8_t hut_in;
bool hut_verbose;
__typeof__(air) air;
static retained_t ret;
static bool listening;
static uint8_t sf_now;
static bool booted;

uint32_t plat_now(void) { return (uint32_t)((uint64_t)now_ms * 1024 / 1000); }
uint8_t plat_inputs(void) { return hut_in; }
void plat_leds(bool y, bool g, bool c) { (void)y; (void)g; (void)c; }
void plat_buzzer(bool on) { (void)on; }
int hut_temp = -123;                             /* 0.1 °C */
#ifdef OLD_HUT                                   /* 1.8 and before: whole degrees */
void plat_measure(uint16_t *mv, int8_t *c) { *mv = 3650; *c = (int8_t)(hut_temp / 10); }
#else
void plat_measure(uint16_t *mv, int16_t *c) { *mv = 3650; *c = (int16_t)hut_temp; }
#endif
uint32_t plat_random(void) { return (uint32_t)rand(); }
void plat_log(const char *f, ...) {
    if (!hut_verbose) return;
    va_list a; va_start(a, f); printf("  %9.2f hut    ", now_ms / 1000.0); vprintf(f, a); puts(""); va_end(a);
}
uint32_t airtime_ms(uint8_t sf, uint8_t len) { return app_airtime(sf, len) * 1000 / 1024; }
bool plat_radio_send(const uint8_t *b, uint8_t len, uint8_t sf, int8_t dbm) {
    memcpy(air.b, b, 14);
    air.on = air.fresh = true; air.sf = sf_now = sf; air.dbm = dbm; air.end = now_ms + airtime_ms(sf, len);
    listening = false;
    return true;
}
void plat_radio_listen(void) { listening = true; }
void plat_radio_sleep(void) { listening = false; }

void hut_boot(bool power_loss) {
    if (power_loss) memset(&ret, 0xA5, sizeof ret);
    memset(&air, 0, sizeof air); listening = false;
    app_init(&ret, KEY);
    booted = true;
}
void hut_poll(void) { if (booted) app_poll(); }
void hut_tx_done(void) { app_on_tx_done(); }
bool hut_listening(uint8_t sf) { return listening && sf == sf_now; }
void hut_header(void) { app_on_rx_activity(true); }
void hut_rx(const uint8_t *p, uint8_t len) { app_on_rx(p, len, -84, 38); }
uint8_t hut_sf(void) { return ret.link_sf; }
uint8_t hut_cfg_ver(void) { return ret.cfg_ver; }
uint8_t hut_queue(void) { return ret.qn; }
uint8_t hut_cooldown(void) { return ret.cfg.cooldown_min[0]; }
uint8_t hut_doors(void) { return ret.doors; }
int8_t hut_start_dbm(void) { return ret.cfg.start_dbm; }
