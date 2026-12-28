/* Runs the house logic against the real hut code and a simulated stock Wio.
   Build and run: make test. "./sim -v" prints everything both ends log. */
#include "../main/house.h"
#include "hut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

extern const uint8_t KEY[16];
static int fails, verbose;
#define CHECK(c) do { if (!(c)) { fails++; printf("  FAIL line %d: %s  (t=%.1f s)\n", __LINE__, #c, now_ms / 1000.0); } } while (0)

uint32_t plat_ms(void) { return now_ms; }
static char logs[60000];
void house_log(const char *f, ...) {
    char s[200];
    va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a);
    if (verbose) printf("  %9.2f house  %s\n", now_ms / 1000.0, s);
    if (strlen(logs) + strlen(s) + 2 < sizeof logs) { strcat(logs, s); strcat(logs, "\n"); }
}
static int count(const char *w) { int n = 0; for (const char *p = logs; (p = strstr(p, w)); p++) n++; return n; }

/* ---- the stock Wio: 9600 baud each way, with the replies seen on the real one ---- */
static struct {
    bool in_reset, test, rx, stuck, dead_tx;
    uint8_t sf; uint32_t up_at;
    char out[32][100]; uint32_t out_at[32]; int head, n; uint32_t line_free;
    char cmd[120]; uint32_t cmd_at;
    bool sending; uint32_t tx_start, tx_end; uint8_t tx[20], tx_len; bool hdr;
    int resets, resets_while_sending, commands;
} W;
static int loss_up, loss_dn, snr_at_14 = 10;
static uint32_t worst_ack; static uint32_t up_end;

static bool restarting;
static void house_restart(void) { saved_t k = H; restarting = true; house_init(KEY, &k, 5); restarting = false; }
static uint32_t uart_ms(size_t n) { return (uint32_t)(n * 10000 / 9600 + 1); }
static void wio_out(const char *s) {
    if (W.n == 32) { fails++; puts("  FAIL Wio output overflow"); return; }
    int i = (W.head + W.n++) % 32;
    strcpy(W.out[i], s);
    if ((int32_t)(W.line_free - now_ms) < 0) W.line_free = now_ms;
    W.line_free += uart_ms(strlen(s) + 2);
    W.out_at[i] = W.line_free;
}
void plat_wio_reset(bool low) {
    if (low && W.sending && !restarting) W.resets_while_sending++;     /* a restarted ESP32 can't know */
    if (low) { W.resets++; bool d = W.dead_tx; int r = W.resets, rs = W.resets_while_sending, c = W.commands; memset(&W, 0, sizeof W); W.resets = r; W.resets_while_sending = rs; W.commands = c; W.dead_tx = d; }
    W.in_reset = low;
    W.up_at = now_ms + 300;
}
void plat_wio_write(const char *s) {
    W.commands++;
    CHECK(strlen(s) > 3 && !strcmp(s + strlen(s) - 2, "\r\n") && strlen(s) < 110);
    CHECK(!W.cmd[0]);
    strcpy(W.cmd, s); W.cmd[strlen(s) - 2] = 0;
    W.cmd_at = now_ms + uart_ms(strlen(s));
}
static void wio_cmd(void) {
    char c[120], s[160]; int a, b;
    strcpy(c, W.cmd); W.cmd[0] = 0;
    if (W.in_reset || W.stuck || W.dead_tx || (int32_t)(now_ms - W.up_at) < 0) return;
    if (!strcmp(c, "AT")) wio_out("+AT: OK");
    else if (!strcmp(c, "AT+MODE=TEST")) { W.test = true; wio_out("+MODE: TEST"); }
    else if (!W.test) wio_out("+TEST: ERROR(-12)");
    else if (sscanf(c, "AT+TEST=RFCFG,%d,SF%d,125,12,15,22,ON,OFF,OFF", &a, &b) == 2) {
        CHECK(a == 915); W.sf = (uint8_t)b; W.rx = false;
        sprintf(s, "+TEST: RFCFG F:915000000, SF%d, BW125K, TXPR:12, RXPR:15, POW:22dBm, CRC:ON, IQ:OFF, NET:OFF", b); wio_out(s);
    } else if (!strcmp(c, "AT+TEST=RXLRPKT")) { W.rx = true; wio_out("+TEST: RXLRPKT"); }
    else if (!strncmp(c, "AT+TEST=TXLRPKT,\"", 17)) {
        W.rx = false; W.tx_len = 0;
        for (char *p = c + 17; *p != '"'; p += 2) { unsigned v; CHECK(sscanf(p, "%2x", &v) == 1); W.tx[W.tx_len++] = (uint8_t)v; }
        sprintf(s, "+TEST: TXLRPKT %s", c + 16); wio_out(s);
        W.sending = true; W.hdr = false; W.tx_start = now_ms; W.tx_end = now_ms + airtime_ms(W.sf, W.tx_len);
        if (now_ms - up_end > worst_ack && now_ms - up_end < 5000) worst_ack = now_ms - up_end;
    } else { fails++; printf("  FAIL unknown command %s\n", c); }
}

static bool up_heard;
static void step(void) {
    now_ms++;
    /* radio, hut to house: the Wio must be listening on that SF for the whole packet */
    if (air.on) {
        bool can = W.rx && !W.in_reset && W.sf == air.sf;
        if (air.fresh) { air.fresh = false; up_heard = can; }
        up_heard = up_heard && can;
        if ((int32_t)(now_ms - air.end) >= 0) {
            air.on = false; up_end = now_ms;
            if (up_heard && rand() % 100 >= loss_up) {
                char s[100];
                int snr = snr_at_14 + air.dbm - 14; if (snr > 11) snr = 11;
                sprintf(s, "+TEST: LEN:14, RSSI:%d, SNR:%d", -95 + snr, snr); wio_out(s);
                int n = sprintf(s, "+TEST: RX \"");
                for (int i = 0; i < 14; i++) n += sprintf(s + n, "%02X", air.b[i]);
                strcpy(s + n, "\""); wio_out(s);
            }
            hut_tx_done();
        }
    }
    if (W.cmd[0] && (int32_t)(now_ms - W.cmd_at) >= 0) wio_cmd();
    if (W.sending) {
        if (!W.hdr && now_ms >= W.tx_start + airtime_ms(W.sf, 0)) { W.hdr = true; if (hut_listening(W.sf)) hut_header(); }
        if (now_ms >= W.tx_end) {
            W.sending = false; wio_out("+TEST: TX DONE");
            if (hut_listening(W.sf) && rand() % 100 >= loss_dn) hut_rx(W.tx, W.tx_len);
        }
    }
    while (W.n && (int32_t)(now_ms - W.out_at[W.head]) >= 0) {
        char s[100]; strcpy(s, W.out[W.head]); W.head = (W.head + 1) % 32; W.n--;
        wio_line(s);
    }
    if (now_ms % 10 == 0) { house_poll(); }
    if (now_ms % 5 == 0 || !hut_queue()) hut_poll();
}
/* The Zigbee side: keep the last value of each attribute, as Home Assistant would */
static uint8_t ha[64][STR_MAX + 1]; static int ha_len[64], frames, ha_lines; static FILE *dump;
static int idx(uint16_t id) { for (int i = 0; i < ATTR_COUNT; i++) if (ATTRS[i].id == id) return i; return -1; }
static void zb(void) {
    uint8_t f[80], n = report_frame(f, 72);
    if (!n) return;
    frames++;
    CHECK(n <= 72 && f[0] == 0x18 && f[2] == 0x0A);
    if (dump) { for (int i = 0; i < n; i++) fprintf(dump, "%02X", f[i]); fputs("\n", dump); }
    for (int i = 3; i < n;) {
        int k = idx((uint16_t)(f[i] | f[i + 1] << 8)); CHECK(k >= 0 && ATTRS[k].type == f[i + 2]); i += 3;
        int len = f[i - 1] == T_STR ? f[i] + 1 : f[i - 1] == T_U32 ? 4 : f[i - 1] == T_U16 || f[i - 1] == T_I16 ? 2 : 1;
        memcpy(ha[k], f + i, (size_t)len); ha_len[k] = len; i += len;
        if (ATTRS[k].id == 0x10) ha_lines++;
    }
}
static int val(uint16_t id) { return ha[idx(id)][0]; }
static bool temp_is(int t) {                     /* 0.1 °C */
#ifdef OLD_HUT
    t = t / 10 * 10;
#endif
    uint8_t *p = ha[idx(0x13)]; return (int16_t)(p[0] | p[1] << 8) == t;
}
static bool str_is(uint16_t id, const char *s) { uint8_t *p = ha[idx(id)]; return p[0] == strlen(s) && !memcmp(p + 1, s, p[0]); }
static void run(uint32_t ms) { while (ms--) { step(); if (now_ms % 50 == 0) zb(); } }
#define SEC_(x) ((x) * 1000u)
#define MIN_(x) ((x) * 60000u)
static void set(uint8_t b, bool v) { if (v) hut_in |= b; else hut_in &= (uint8_t)~b; }
static void press(uint8_t b) { set(b, 1); run(200); set(b, 0); run(300); }
static void start(const char *name) {
    puts(name);
    logs[0] = 0; loss_up = loss_dn = 0; snr_at_14 = 10; hut_in = 0; memset(&W, 0, sizeof W); worst_ack = 0;
    memset(ha, 0, sizeof ha);
    house_init(KEY, NULL, 77);
    run(SEC_(4)); CHECK(wio_ok());
    hut_boot(true); run(SEC_(30));
    CHECK(count("Hut started") == 1); CHECK(hut_cfg_ver() == 77 && val(0x11) == 1 && val(4) == 1); CHECK(count("Settings applied") == 1);
}
/* fast-forward idle time: 1 ms steps are only needed around events */
static void idle(uint32_t ms) {
    uint32_t end = now_ms + ms;
    while ((int32_t)(end - now_ms) > 0) {
        if (!air.on && !hut_queue() && !W.cmd[0] && !W.sending && !W.n && wio_ok()) { now_ms += 999; if (now_ms % 1000) now_ms -= now_ms % 1000; house_poll(); hut_poll(); zb(); }
        step();
    }
}

static void random_visits(int from, int to);

/* sim [-v] [-f frames.txt]  the fixed cases
   sim -r 1 40               random cases with these seeds; the Makefile runs several ranges at once */
int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "-r")) { random_visits(atoi(argv[2]), atoi(argv[3])); goto done; }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) verbose = hut_verbose = 1;
        else if (!strcmp(argv[i], "-f") && i + 1 < argc) dump = fopen(argv[++i], "w");
    }

    start("carrier delivers, then Bill collects");
    set(1, 1); run(SEC_(3)); CHECK(val(2) && val(0) && !val(3)); CHECK(str_is(5, "Mail door opened"));
    set(1, 0); run(SEC_(20)); CHECK(val(2) && !val(0)); CHECK(str_is(5, "Mail door closed")); CHECK(str_is(0xC, "SF9 · 14 dBm · 1 try"));
    set(1, 1); run(SEC_(5)); press(4); run(SEC_(3)); CHECK(!val(2) && val(0)); CHECK(str_is(5, "Mail collected"));
    set(1, 0); run(SEC_(20)); CHECK(!val(2) && !val(0));
    set(2, 1); run(MIN_(6)); CHECK(val(3) && val(1)); CHECK(str_is(5, "Package door left open"));
    press(8); set(2, 0); run(SEC_(20)); CHECK(!val(3) && !val(1)); CHECK(count("Packages collected") == 1);
    CHECK(H.duplicates == 0 && H.missed == 0); CHECK(ha[idx(6)][0] + 256 * ha[idx(6)][1] == 3650); CHECK(temp_is(hut_temp));
    printf("  slowest answer started %u ms after the message ended (limit 1500)\n", worst_ack); CHECK(worst_ack < 1000);

    start("temperatures above and below zero");
    for (int i = 0; i < 9; i++) {
        hut_temp = (int[]){0, 1, 9, 194, 1000, -1, -3, -10, -299}[i];
        press(16); run(SEC_(8)); CHECK(temp_is(hut_temp));
    }
    hut_temp = -123;

    start("lost answers: one event, counted once");
    loss_dn = 100; set(1, 1); run(SEC_(4)); loss_dn = 0; run(SEC_(20));
    CHECK(count("Mail door opened") == 1); CHECK(H.duplicates > 0 && H.missed == 0); CHECK(hut_queue() == 0);

    start("settings from Home Assistant");
    attr_write(0x100, 0); attr_write(0x103, 5); run(SEC_(1)); CHECK(val(0x11) == 0); CHECK(H.ver == 78);
    press(16); run(SEC_(10)); CHECK(val(0x11) == 1 && hut_cfg_ver() == 78 && hut_cooldown() == 0);
    attr_write(0x106, 5); run(SEC_(1)); CHECK(val(0x106) == 14); CHECK(count("auto-power is on") == 1);
    ha[idx(0x106)][0] = 5; attr_write(0x106, 5); run(SEC_(1)); CHECK(val(0x106) == 14);     /* snaps back */
    attr_write(0x10B, 0); attr_write(0x106, 5); run(SEC_(1)); CHECK(val(0x106) == 5);
    press(16); run(SEC_(10)); CHECK(hut_start_dbm() == 5);
    attr_write(0x107, 3); run(SEC_(1)); CHECK(val(0x106) == 3 && val(0x107) == 3);

    start("SF change by hand, then the hut loses power");
    attr_write(0x109, 7); press(16); run(SEC_(20)); CHECK(hut_sf() == 7 && H.sf == 7 && val(0x11) == 1);
    set(1, 1); run(SEC_(3)); CHECK(val(2)); CHECK(str_is(0xC, "SF7 · 14 dBm · 1 try")); set(1, 0); run(SEC_(20));
    hut_boot(true); run(MIN_(3)); CHECK(hut_queue() == 1);       /* it's on SF9 and we aren't: known, and why SF9 is the default */
    for (int h = 0; h < 32; h++) idle(MIN_(60));
    CHECK(count("Nothing heard from the hut for 26 hours") == 1); CHECK(hut_queue() == 0 && hut_sf() == 7 && val(4) == 1);

    start("SF change with the answer lost: both ends meet again");
    attr_write(0x10B, 0);                                        /* auto-power would change settings of its own */
    for (int k = 0; k < 25; k++) {
        attr_write(0x109, (uint8_t)(7 + k % 4)); loss_dn = loss_up = 50; press(16); run(MIN_(3)); loss_dn = loss_up = 0;
        press(16); run(MIN_(8)); press(16); run(MIN_(2));
        CHECK(H.sf == hut_sf() && hut_cfg_ver() == H.ver && hut_queue() == 0);
    }

    start("stuck Wio: found by the 5-minute check, before a message arrives");
    int r = W.resets; W.stuck = true; run(MIN_(6)); CHECK(W.resets == r + 1 && wio_ok()); CHECK(count("stopped answering") == 1 && count("working again") == 1);
    set(1, 1); run(SEC_(3)); CHECK(val(2) && hut_queue() == 0); set(1, 0); run(SEC_(20));

    start("stuck Wio: found when a message needs an answer");
    r = W.resets; W.stuck = true; set(1, 1); run(SEC_(15)); CHECK(W.resets == r + 1); CHECK(hut_queue() == 0); CHECK(count("Mail door opened") == 1); CHECK(W.resets_while_sending == 0);

    start("Wio unplugged for a while: keeps trying, logs it once");
    W.dead_tx = true; run(MIN_(8)); CHECK(count("stopped answering") == 1 && !wio_ok()); W.dead_tx = false; run(SEC_(10)); CHECK(wio_ok());

    start("house restarts between a message and its repeat");
    loss_dn = 100; set(2, 1); run(SEC_(2)); CHECK(val(3)); house_restart(); loss_dn = 0; run(SEC_(20));
    CHECK(val(3) && H.ver == 77 && hut_queue() == 0); CHECK(count("Package door opened") == 1);

    start("hut battery change, twice in a row");
    hut_boot(true); run(SEC_(20)); hut_boot(true); run(SEC_(20)); CHECK(count("Hut started") == 3); CHECK(hut_cfg_ver() == 77);
    set(1, 1); run(SEC_(3)); CHECK(val(2));

    start("wrong key, garbage, short packets");
    uint8_t bad[14] = {1, 9, 0, 4}; uint32_t rec = H.received; house_packet(bad, 14, -80, 9); house_packet(bad, 5, -80, 9);
    wio_line("+TEST: RX \"ZZ\""); wio_line("+TEST: RX \"0"); wio_line(""); CHECK(H.received == rec && !H.has);

    start("sweep");
    attr_write(0x110, 1); run(SEC_(1)); CHECK(val(0x110) == 1); press(16); run(SEC_(40)); CHECK(val(0x110) == 0);
    set(1, 1); run(SEC_(110)); CHECK(str_is(0x12, "SF7 88888 SF8 88888 SF9 88888 SF10 88888")); CHECK(val(2) && hut_queue() == 0); CHECK(count("8 heard") == 20);
    int before = ha_lines; run(SEC_(15)); (void)before; CHECK(H.sf == 9);

    start("auto-power: strong link steps down, weak link steps up");
    for (int i = 0; i < 12; i++) { press(16); run(SEC_(20)); }
    printf("  strong: %d dBm\n", H.cfg.start_dbm); CHECK(H.cfg.start_dbm < 14 && hut_start_dbm() == H.cfg.start_dbm);
    snr_at_14 = 0; for (int i = 0; i < 12; i++) { press(16); run(SEC_(20)); }
    printf("  weak: %d dBm\n", H.cfg.start_dbm); CHECK(H.cfg.start_dbm >= 11); CHECK(H.sf == 9);
    int v = H.ver; for (int i = 0; i < 40; i++) { press(16); run(SEC_(20)); } CHECK(H.ver == v);     /* it settles */

    start("auto-SF on: goes faster on a strong link, and settles");
    attr_write(0x10A, 1); for (int i = 0; i < 30; i++) { press(16); run(SEC_(20)); }
    printf("  SF%d, %d dBm\n", H.sf, H.cfg.start_dbm); CHECK(H.sf == 7 && hut_sf() == 7); v = H.ver; for (int i = 0; i < 40; i++) { press(16); run(SEC_(20)); } CHECK(H.ver == v);
    attr_write(0x109, 10); run(SEC_(1)); CHECK(val(0x109) == 7);

    start("hut out of touch for 27 hours, then back");
    air.on = false; W.dead_tx = false; loss_up = 100; idle(MIN_(60 * 27)); run(SEC_(1)); CHECK(val(4) == 0); loss_up = 0; press(16); run(SEC_(20)); CHECK(val(4) == 1);

    if (dump) fclose(dump);
done:
    printf(fails ? "%d FAILURES\n" : "all passed\n", fails);
    return fails != 0;
}

static void random_visits(int from, int to) {
    start("random doors, buttons, loss, Wio lockups and house restarts (seeded)");
    for (int seed = from; seed <= to; seed++) {
        srand((unsigned)seed); loss_up = rand() % 60; loss_dn = rand() % 60;
        bool has[2] = {H.has & 1, H.has >> 1 & 1};
        for (int i = 0; i < 12; i++) {
            int d = rand() % 2; set((uint8_t)(1 << d), 1); run((uint32_t)rand() % 20000 + 300);
            has[d] = true;
            if (rand() % 3 == 0) { press((uint8_t)(4 << d)); has[d] = false; }
            set((uint8_t)(1 << d), 0); run((uint32_t)rand() % 60000 + 300);
            if (rand() % 6 == 0) W.stuck = true;
            if (rand() % 8 == 0) house_restart();
        }
        loss_up = loss_dn = 0; press(16); run(MIN_(2));
        CHECK(hut_queue() == 0); CHECK(H.doors == 0 && !val(0) && !val(1)); CHECK(val(2) == (H.has & 1) && val(3) == (H.has >> 1 & 1));
        /* An opening hidden by the hut's cooldown isn't sent, so "has" may be off only in that case. */
        for (int d = 0; d < 2; d++) if ((H.has >> d & 1) && !has[d]) { CHECK(!"still has mail after collected"); }
        idle(MIN_(20));
    }
    CHECK(W.resets_while_sending == 0);
}
