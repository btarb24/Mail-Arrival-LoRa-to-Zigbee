#include "wio.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define FREQ_MHZ     915
#define TX_DBM       22
#define RESET_MS     100
#define BOOT_MS      1000
#define REPLY_MS     500                         /* every command is answered well within this */
#define CHECK_MS     (5 * 60 * 1000)             /* how often an idle Wio is checked */

enum { OP_AT, OP_MODE, OP_RFCFG, OP_RX, OP_TX, OP_N };
enum { ST_RESET, ST_BOOT, ST_WAIT, ST_IDLE };
static const char *const REPLY[OP_N] = {"+AT: OK", "+MODE: TEST", "+TEST: RFCFG", "+TEST: RXLRPKT", "+TEST: TX DONE"};

static struct {
    uint8_t state, op, sf, sf_set, tries;
    bool todo[OP_N], sending, ok, complained;
    uint8_t tx[32], tx_len;
    int rssi, snr;
    uint32_t at, check_at;
} w;

static bool due(uint32_t t) { return (int32_t)(plat_ms() - t) >= 0; }

static void start_reset(void) {
    memset(w.todo, 0, sizeof w.todo);
    w.sending = w.ok = false;
    w.state = ST_RESET;
    w.at = plat_ms() + RESET_MS;
    plat_wio_reset(true);
}

static void send_op(void) {
    char s[96];
    uint32_t wait = REPLY_MS;
    switch (w.op) {
    case OP_AT:   strcpy(s, "AT\r\n"); break;
    case OP_MODE: strcpy(s, "AT+MODE=TEST\r\n"); break;
    case OP_RFCFG:
        w.sf_set = w.sf;
        snprintf(s, sizeof s, "AT+TEST=RFCFG,%d,SF%u,125,12,15,%d,ON,OFF,OFF\r\n", FREQ_MHZ, w.sf, TX_DBM);
        break;
    case OP_RX:   strcpy(s, "AT+TEST=RXLRPKT\r\n"); break;
    default: {
        int n = sprintf(s, "AT+TEST=TXLRPKT,\"");
        for (uint8_t i = 0; i < w.tx_len; i++) n += sprintf(s + n, "%02X", w.tx[i]);
        strcpy(s + n, "\"\r\n");
        break; }
    }
    w.state = ST_WAIT;
    w.at = plat_ms() + wait;
    plat_wio_write(s);
}

static void next_op(void) {
    /* A waiting answer goes first, because the hut only listens for 1.5 s. */
    static const uint8_t ORDER[] = {OP_AT, OP_MODE, OP_TX, OP_RFCFG, OP_RX};
    for (unsigned i = 0; i < sizeof ORDER; i++) {
        if (!w.todo[ORDER[i]]) continue;
        w.op = ORDER[i];
        w.tries = 0;
        w.sending = false;
        send_op();
        return;
    }
    if (w.complained) house_log("house Wio is working again");
    w.complained = false;
    w.ok = true;
    w.state = ST_IDLE;
    w.check_at = plat_ms() + CHECK_MS;
}

void wio_init(uint8_t sf) {
    memset(&w, 0, sizeof w);
    w.sf = sf;
    start_reset();
}

bool wio_ok(void) { return w.ok; }

void wio_set_sf(uint8_t sf) {
    if (sf == w.sf) return;
    w.sf = sf;
    if (w.state == ST_RESET || w.state == ST_BOOT) return;      /* setup will use it */
    w.todo[OP_RFCFG] = w.todo[OP_RX] = true;
    if (w.state == ST_IDLE) next_op();
}

void wio_send(const uint8_t *p, uint8_t len) {
    if (w.state == ST_RESET || w.state == ST_BOOT || len > sizeof w.tx) return;
    memcpy(w.tx, p, len);
    w.tx_len = len;
    w.todo[OP_TX] = w.todo[OP_RX] = true;
    if (w.state == ST_IDLE) next_op();
}

static void no_reply(void) {
    /* Once the Wio has confirmed that it's sending, a second try would only be late. */
    if (!w.sending && w.tries++ == 0) { send_op(); return; }
    if (!w.complained) house_log("house Wio stopped answering, resetting it");
    w.complained = true;
    start_reset();
}

static void received(const char *hex) {
    uint8_t p[32], n = 0;
    for (; n < sizeof p; n++) {
        char b[3] = {hex[2 * n], 0, 0}, *end;
        if (!b[0] || b[0] == '"') break;
        b[1] = hex[2 * n + 1];
        p[n] = (uint8_t)strtoul(b, &end, 16);
        if (*end || !b[1]) return;
    }
    house_packet(p, n, w.rssi, w.snr);
}

void wio_line(const char *s) {
    const char *q;
    if (w.state == ST_RESET || w.state == ST_BOOT) return;
    if ((q = strstr(s, "RSSI:")) != NULL) {
        w.rssi = atoi(q + 5);
        if ((q = strstr(q, "SNR:")) != NULL) w.snr = atoi(q + 4);
        return;
    }
    if ((q = strstr(s, "+TEST: RX \"")) != NULL) { received(q + 11); return; }
    if (w.state != ST_WAIT) return;
    if (w.op == OP_TX && strstr(s, "+TEST: TXLRPKT")) {          /* it's on the air: never reset it now */
        w.sending = true;
        w.at = plat_ms() + 4000;                                 /* longest answer is about 1.5 s, at SF12 */
        return;
    }
    if (strstr(s, REPLY[w.op])) {
        w.todo[w.op] = false;
        if (w.op == OP_RFCFG && w.sf != w.sf_set) w.todo[OP_RFCFG] = true;
        next_op();
    } else if (strstr(s, "ERROR")) no_reply();
}

void wio_poll(void) {
    switch (w.state) {
    case ST_RESET:
        if (!due(w.at)) break;
        plat_wio_reset(false);
        w.state = ST_BOOT;
        w.at = plat_ms() + BOOT_MS;
        break;
    case ST_BOOT:
        if (!due(w.at)) break;
        w.todo[OP_AT] = w.todo[OP_MODE] = w.todo[OP_RFCFG] = w.todo[OP_RX] = true;
        next_op();
        break;
    case ST_WAIT:
        if (due(w.at)) no_reply();
        break;
    case ST_IDLE:
        if (!due(w.check_at)) break;
        w.todo[OP_AT] = w.todo[OP_RX] = true;
        next_op();
        break;
    }
}
