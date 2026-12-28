/* Package hut logic: doors, buttons, cooldown, queue, retries, LEDs, buzzer, sweep.
   No hardware access here, so the same file runs in test/sim.c on a PC.
   The behaviour is specified in docs/DESIGN.md. */
#include "app.h"
#include "cmac.h"
#include <string.h>
#include <stddef.h>
#include <stdlib.h>

enum { M_DOOR = 1, M_CHECKIN, M_FETCH, M_BOOT, M_APPLIED, M_SWEEP, M_COLLECTED, M_ACK = 8, M_ACKCFG = 9 };
enum { EV_OPENED = 0, EV_CLOSED, EV_ABANDONED };
enum { SW_START = 1, SW_PACKET, SW_DONE };
enum { L_IDLE, L_TX, L_ACK, L_GAP, L_SWEEP_WAIT, L_SWEEP_TX };
enum { LED_OFF, LED_BUSY, LED_OK, LED_FAIL, LED_BLIP };

#define MAGIC          0x4D424F31u           /* change when retained_t changes */
#define HOME_SF        9                     /* both ends fall back to this */
#define DEBOUNCE       MS(20)
#define CLOSE_SETTLE   SEC(10)
#define ACK_WINDOW     MS(1500)              /* the ack must have started by then */
#define CAMERA_ON      MS(500)               /* lit part of each second */
#define POWER_STEP     3

#define SWEEP_LEAD     SEC(5)
#define SWEEP_SLOT     SEC(25)
#define SWEEP_GUARD    SEC(2)
#define SWEEP_GAP      MS(160)
#define SWEEP_PACKETS  40
static const int8_t SWEEP_DBM[5] = {14, 8, 5, 2, 0};

static const config_t DEFAULTS = {
    .cooldown_min = {15, 15}, .abandoned_min = 5, .stay_s = 10,
    .link_mode = 0x02 | ((HOME_SF - 7) << 4), .start_dbm = 14, .max_dbm = 22, .retries = 6,
    .checkin_h = 24, .buzzer = 0x02 | (2 << 2), .camera_min = 10,
};

/* Buzzer patterns: on, off, on ... in ms, ending with 0 */
static const uint16_t PATTERNS[8][8] = {
    {200, 0},                          /* 0 one short chirp */
    {120, 120, 120, 0},                /* 1 two chirps */
    {120, 120, 120, 120, 120, 0},      /* 2 three chirps */
    {1000, 0},                         /* 3 one long */
    {500, 300, 500, 0},                /* 4 two long */
    {60, 60, 60, 60, 60, 60, 60, 0},   /* 5 trill */
    {120, 120, 600, 0},                /* 6 short-long */
    {2000, 0},                         /* 7 two seconds */
};

static const char *const DOOR[2] = {"mail", "package"};
static const char *const EVENT[3] = {"opened", "closed", "abandoned"};
static const char *const TYPE[8] = {"?", "door", "check-in", "fetch", "boot", "config applied", "sweep", "collected"};

static retained_t *R;
static uint8_t key[16];
static bool has_key;
static uint32_t now, nxt;

static struct { bool pending; uint32_t at; } deb[IN_COUNT];
static uint8_t stable;

static struct {
    uint32_t opened_at, abandon_from, cool_at, end_at;
    bool cooling, collected, ending, abandoned;
} dr[2];

static struct {
    uint8_t state, attempt, n_main, n_total, sf, told, told_seq, fails;   /* told: door bits in any try of message told_seq */
    int8_t dbm;
    bool offline;                   /* a whole round went unanswered, and nothing was acked since */
    uint32_t at, hard, next_at;     /* at: this state's deadline */
    uint16_t mv;
    int16_t temp;                                /* 0.1 °C */
} lk;

static struct { uint8_t slot, n; uint32_t t0; } sw;
static struct { uint8_t state; uint32_t until, since; } led;
static struct { bool armed, on; uint8_t pat, step; uint32_t at; } bz;
static uint32_t checkin_at;
static bool cam_done;

/* ---- helpers ---- */

static bool due(uint32_t t) { return (int32_t)(now - t) >= 0; }
static void need(uint32_t t) { if ((int32_t)(t - nxt) < 0) nxt = t; }
static bool on_air(void) { return lk.state == L_TX || lk.state == L_SWEEP_TX; }
static bool linked_busy(void) { return lk.state != L_IDLE; }
static bool no_answer(void) {                /* offline, or at least one try has just failed */
    return lk.offline || (lk.attempt && (lk.state == L_TX || lk.state == L_ACK || lk.state == L_GAP));
}

static uint32_t checksum(const retained_t *r) {
    const uint8_t *p = (const uint8_t *)r;
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < offsetof(retained_t, sum); i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static void seal(void) { R->sum = checksum(R); }

static uint8_t cfg_sf(void) { return 7 + ((R->cfg.link_mode >> 4) & 7); }

static void clamp_cfg(config_t *c) {
    if (((c->link_mode >> 4) & 7) > 5) c->link_mode = (c->link_mode & 0x0F) | ((HOME_SF - 7) << 4);
    if (c->max_dbm > 22) c->max_dbm = 22;
    if (c->max_dbm < -9) c->max_dbm = -9;
    if (c->start_dbm > c->max_dbm) c->start_dbm = c->max_dbm;
    if (c->start_dbm < -9) c->start_dbm = -9;
    if (c->retries > 15) c->retries = 15;
}

/* LoRa time on air: 125 kHz, CR 4/5, explicit header, CRC, 12-symbol preamble */
uint32_t app_airtime(uint8_t sf, uint8_t len) {
    int de = sf >= 11, num = 8 * len - 4 * sf + 44, den = 4 * (sf - 2 * de);
    int sym = 8 + (num > 0 ? (num + den - 1) / den * 5 : 0);
    uint32_t quarter = (uint32_t)(sym * 4 + 65);                 /* 12 + 4.25 = 16.25 preamble */
    return (quarter << sf) * 1024u / 500000u + 1;
}
static uint32_t symbols(uint8_t sf, uint32_t n) { return (n << sf) * 1024u / 125000u + 1; }

/* ---- LEDs ---- */

static void blip(void) { led.state = LED_BLIP; led.until = now + MS(200); }
static void led_busy(void) { if (R->cfg.stay_s) led.state = LED_BUSY; }
static void led_result(bool ok) {
    if (led.state != LED_BUSY && led.state != LED_OK) return;    /* nobody is watching */
    led.state = ok ? LED_OK : LED_FAIL;
    led.since = now;
    led.until = now + SEC(R->cfg.stay_s);
}

static void leds_poll(void) {
    if ((led.state == LED_OK || led.state == LED_FAIL || led.state == LED_BLIP) && due(led.until)) led.state = LED_OFF;
    bool y = false, g = false, cam = false;
    switch (led.state) {
    case LED_BUSY: y = lk.state != L_TX; break;                   /* off while sending = flicker */
    case LED_OK:   y = lk.state != L_TX; g = true; need(led.until); break;
    case LED_BLIP: y = true; need(led.until); break;
    case LED_FAIL: {
        uint32_t p = (now - led.since) / MS(100);
        y = !(p & 1);
        need(led.since + (p + 1) * MS(100)); need(led.until);
        break; }
    }
    if ((R->doors & 2) && R->cfg.camera_min && !cam_done) {
        uint32_t t = now - dr[1].opened_at;
        if (t >= MIN(R->cfg.camera_min)) cam_done = true;
        else {
            uint32_t ph = t % SEC(1);
            bool lit = ph < CAMERA_ON;
            cam = lit && !on_air();              /* dark while sending, to keep the battery load down */
            need(now + (lit ? CAMERA_ON : SEC(1)) - ph);
        }
    }
    plat_leds(y, g, cam);
}

/* ---- buzzer (never starts a beep during a transmission, to keep the battery load down) ---- */

static void buzz(uint8_t pat, uint32_t delay) {
    if (bz.on) return;
    bz.armed = true; bz.pat = pat & 7; bz.step = 0; bz.at = now + delay;
}
void app_test_buzzer(uint8_t pat) { now = plat_now(); buzz(pat, 0); }

static void buzzer_poll(void) {
    while (bz.armed && due(bz.at)) {
        uint16_t len = PATTERNS[bz.pat][bz.step];
        bool on = len && !(bz.step & 1);
        if (on && on_air()) return;   /* resumes on tx done */
        plat_buzzer(on);
        bz.on = on;
        if (!len) { bz.armed = false; return; }
        bz.at = now + MS(len);
        bz.step++;
    }
    if (bz.armed) need(bz.at);
}

/* ---- message queue ---- */

static void q_remove(uint8_t i) {
    R->qn--;
    memmove(&R->q[i], &R->q[i + 1], (R->qn - i) * sizeof(msg_t));
}

static bool in_flight(uint8_t i) { return i == 0 && linked_busy(); }

static void q_make_room(void) {              /* only after a long outage: drop the oldest */
    uint8_t i = 0;
    while (i < QMAX - 1 && (in_flight(i) || R->q[i].type == M_BOOT)) i++;    /* boot resets the house's duplicate check */
    plat_log("queue full, dropped a %s message (seq %u)", TYPE[R->q[i].type], R->q[i].seq);
    q_remove(i);
}

/* Does a newer message about the same door make an older one pointless?
   Opened and collected replace everything, closed replaces abandoned, abandoned replaces nothing.
   A repeat of the same event (possible after a reset) also replaces the first one. */
static bool replaces(const msg_t *new, const msg_t *old) {
    if (!new->door || new->door != old->door) return false;
    if (new->type == M_COLLECTED || new->event == EV_OPENED) return true;
    return old->type == M_DOOR && (old->event == new->event || (new->event == EV_CLOSED && old->event == EV_ABANDONED));
}

static void q_clean(const msg_t *new) {
    for (uint8_t i = R->qn; i-- > 0;)
        if (replaces(new, &R->q[i]) && !in_flight(i)) q_remove(i);
}
static bool q_replaced(uint8_t i) {          /* by something queued while it was being sent */
    for (uint8_t j = i + 1; j < R->qn; j++)
        if (replaces(&R->q[j], &R->q[i])) return true;
    return false;
}

/* door is 0 none, 1 mail, 2 package. human: someone is at the hut, so use the LEDs. */
static bool enqueue(uint8_t type, uint8_t door, uint8_t event, uint8_t phase, bool human) {
    if (human) led_busy();
    if (!has_key) {
        plat_log("%s not sent: no key set", TYPE[type]);
        led_result(false);
        return false;
    }
    if (type != M_CHECKIN) {                 /* news: try right away, even during a long wait */
        lk.fails = 0;
        if (lk.state == L_IDLE && (int32_t)(lk.next_at - now) > (int32_t)SEC(2)) lk.next_at = now;
    }
    if (type != M_DOOR && type != M_COLLECTED)
        for (uint8_t i = 0; i < R->qn; i++)
            if (R->q[i].type == type && R->q[i].phase == phase && !in_flight(i)) return true;
    msg_t m = {.type = type, .door = door, .event = event, .phase = phase, .seq = ++R->seq, .tries = 0};
    q_clean(&m);
    if (R->qn == QMAX) q_make_room();
    if (type == M_BOOT && !linked_busy()) {
        memmove(&R->q[1], &R->q[0], R->qn * sizeof(msg_t));
        R->q[0] = m;
    } else R->q[R->qn] = m;
    R->qn++;
    if (type == M_DOOR) plat_log("%s door %s (seq %u)", DOOR[door - 1], EVENT[event], m.seq);
    else if (type == M_COLLECTED) plat_log("%s collected (seq %u)", DOOR[door - 1], m.seq);
    else plat_log("%s queued (seq %u)", TYPE[type], m.seq);
    return true;
}

/* ---- doors and buttons ---- */

static bool cooling(uint8_t d) {
    if (dr[d].cooling && now - dr[d].cool_at >= MIN(R->cfg.cooldown_min[d])) dr[d].cooling = false;
    if (dr[d].ending && due(dr[d].end_at)) dr[d].cooling = false;
    if (!dr[d].cooling) dr[d].ending = false;
    return dr[d].cooling;
}

/* After "collected", the cooldown ends shortly after the door shuts, so a door that
   bounces on closing isn't taken for new mail. */
static void end_cooldown(uint8_t d) {
    dr[d].collected = false;
    if (!cooling(d)) return;
    dr[d].ending = true;
    dr[d].end_at = now + CLOSE_SETTLE;
}

static void door_changed(uint8_t d, bool open) {
    uint8_t bit = 1u << d;
    if (open) {
        R->doors |= bit;
        dr[d].opened_at = dr[d].abandon_from = now;
        dr[d].abandoned = false;
        if (d == 1) cam_done = false;
        if (R->cfg.buzzer & bit) buzz(R->cfg.buzzer >> 5, ((R->cfg.buzzer >> 2) & 7) * SEC(1) / 2);
        /* The cooldown only spares the house, so it's off while the house isn't answering.
           The 10 s after "collected" still count: a bounce there would look like new mail. */
        if (cooling(d) && (dr[d].ending || !no_answer())) {
            R->reported &= ~bit;
            plat_log("%s door opened, in cooldown, not sent", DOOR[d]);
            if (R->cfg.stay_s && led.state == LED_OFF) blip();
            return;
        }
        if (enqueue(M_DOOR, d + 1, EV_OPENED, 0, true)) {
            R->reported |= bit;
            dr[d].cooling = R->cfg.cooldown_min[d] != 0;
            dr[d].cool_at = now;
            dr[d].collected = dr[d].ending = false;
        }
    } else {
        R->doors &= ~bit;
        if (dr[d].collected) end_cooldown(d);
        if ((R->reported | R->house_open) & bit) enqueue(M_DOOR, d + 1, EV_CLOSED, 0, true);
        else plat_log("%s door closed, not sent", DOOR[d]);
        R->reported &= ~bit;
    }
}

static void input_changed(uint8_t i, bool active) {
    switch (1u << i) {
    case IN_MAIL_OPEN: door_changed(0, active); break;
    case IN_PKG_OPEN:  door_changed(1, active); break;
    case IN_MAIL_BTN:
    case IN_PKG_BTN: {
        uint8_t d = (1u << i) == IN_PKG_BTN;
        if (!active) break;
        enqueue(M_COLLECTED, d + 1, 0, 0, true);
        if (R->doors & (1u << d)) {
            dr[d].collected = true;          /* cooldown ends when it closes */
            dr[d].abandon_from = now;        /* someone is here, so start that timer again */
            dr[d].abandoned = false;
        } else end_cooldown(d);
        break; }
    case IN_WAKE_BTN: if (active) enqueue(M_FETCH, 0, 0, 0, true); break;
    }
}

static void inputs_poll(void) {
    uint8_t raw = plat_inputs();
    for (uint8_t i = 0; i < IN_COUNT; i++) {
        uint8_t b = 1u << i;
        if (!((raw ^ stable) & b)) { deb[i].pending = false; continue; }
        if (!deb[i].pending) { deb[i].pending = true; deb[i].at = now + DEBOUNCE; }
        if (due(deb[i].at)) {
            deb[i].pending = false;
            stable ^= b;
            input_changed(i, stable & b);
        } else need(deb[i].at);
    }
}

static void timers_poll(void) {
    for (uint8_t d = 0; d < 2; d++) {
        (void)cooling(d);
        if ((R->doors >> d & 1) && !dr[d].abandoned && R->cfg.abandoned_min) {
            uint32_t t = dr[d].abandon_from + MIN(R->cfg.abandoned_min);
            if (due(t)) {
                dr[d].abandoned = true;
                R->reported |= 1u << d;
                enqueue(M_DOOR, d + 1, EV_ABANDONED, 0, false);
            } else need(t);
        }
        if (dr[d].ending) need(dr[d].end_at);
        if (dr[d].cooling) need(dr[d].cool_at + MIN(R->cfg.cooldown_min[d]));
    }
    if (R->cfg.checkin_h) {
        if (now - checkin_at >= HOUR(R->cfg.checkin_h)) { checkin_at = now; enqueue(M_CHECKIN, 0, 0, 0, false); }
        need(checkin_at + HOUR(R->cfg.checkin_h));
    } else checkin_at = now;
}

/* ---- radio link ---- */

static void build(uint8_t *p, uint8_t type, uint8_t seq, uint8_t tries, uint8_t doors, int8_t dbm) {
    int b = ((int)lk.mv - 2000) / 10;
    int t = lk.temp < -1280 ? -1280 : lk.temp > 1279 ? 1279 : lk.temp;
    int tenths = (t % 10 + 10) % 10;         /* always up from the whole degrees: -0.3 is -1 and 7 tenths */
    uint8_t mac[16];
    p[0] = (uint8_t)(type | tenths << 4); p[1] = seq; p[2] = tries; p[3] = doors;
    p[4] = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
    p[5] = (uint8_t)dbm;
    p[6] = R->cfg_ver;
    p[7] = R->ack_rssi;
    p[8] = (uint8_t)R->ack_snr4;
    p[9] = (uint8_t)((t - tenths) / 10);
    aes_cmac(key, p, 10, mac);
    memcpy(p + 10, mac, 4);
}

static void start_try(void) {
    msg_t *m = &R->q[0];
    uint8_t p[14];
    bool fallback = lk.attempt >= lk.n_main;
    int dbm = R->cfg.start_dbm + POWER_STEP * lk.attempt;
    if (dbm > R->cfg.max_dbm || lk.fails || fallback) dbm = R->cfg.max_dbm;
    lk.dbm = (int8_t)dbm;
    lk.sf = fallback ? HOME_SF : R->link_sf;
    if (!m->tries || m->seq != lk.told_seq) lk.told = 0;
    lk.told_seq = m->seq;
    lk.told |= R->doors;                     /* the house may have heard an earlier try, not this one */
    build(p, m->type, m->seq, m->tries, R->doors | (m->door << 2) | (m->event << 4) | (m->phase << 6), lk.dbm);
    plat_log("send %s seq %u try %u SF%u %d dBm", TYPE[m->type], m->seq, m->tries + 1, lk.sf, lk.dbm);
    if (m->tries < 255) m->tries++;
    lk.state = L_TX;
    lk.at = now + app_airtime(lk.sf, 14) + SEC(1);
    leds_poll();                             /* camera LED off before the radio starts */
    if (!plat_radio_send(p, 14, lk.sf, lk.dbm)) app_on_tx_fail();
}

static void start_round(void) {
    plat_measure(&lk.mv, &lk.temp);
    lk.attempt = 0;
    lk.n_main = lk.fails ? 2 : 1 + R->cfg.retries;
    lk.n_total = lk.n_main + (R->link_sf != HOME_SF ? 3 : 0);
    start_try();
}

static void round_failed(void) {
    static const uint8_t WAIT_MIN[] = {1, 5, 15, 60, 180};
    msg_t *m = &R->q[0];
    plat_radio_sleep();
    lk.state = L_IDLE;
    lk.next_at = now + MIN(WAIT_MIN[lk.fails < 5 ? lk.fails : 4]);
    if (lk.fails < 255) lk.fails++;
    lk.offline = true;
    plat_log("no answer from the house, next round in %lu s", (unsigned long)((lk.next_at - now) / 1024));
    if (m->type == M_FETCH || m->type == M_SWEEP || q_replaced(0)) q_remove(0);   /* pointless later on */
    led_result(false);
}

static void try_failed(void) {
    if (++lk.attempt >= lk.n_total) { round_failed(); return; }
    lk.state = L_GAP;
    lk.at = now + MS(100) + plat_random() % MS(500);
}

void app_on_tx_done(void) {
    now = plat_now();
    if (lk.state == L_SWEEP_TX) { lk.state = L_SWEEP_WAIT; lk.at = now + SWEEP_GAP; return; }
    if (lk.state != L_TX) return;
    lk.state = L_ACK;
    lk.at = now + ACK_WINDOW + symbols(lk.sf, 8);
    lk.hard = lk.at + app_airtime(lk.sf, 19) * 2;
    plat_radio_listen();
}

void app_on_tx_fail(void) {
    now = plat_now();
    plat_log("radio fault");
    plat_radio_sleep();                                          /* next send starts it afresh */
    if (lk.state == L_TX) try_failed();
    else if (lk.state == L_SWEEP_TX) { lk.state = L_SWEEP_WAIT; lk.at = now + SWEEP_GAP; }
}

void app_on_rx_activity(bool header) {       /* an ack may have started: don't cut it off */
    now = plat_now();
    if (lk.state != L_ACK) return;
    uint32_t t = now + (header ? app_airtime(lk.sf, 19) : symbols(lk.sf, 40)) + MS(50);
    if ((int32_t)(t - lk.hard) > 0) t = lk.hard;
    if ((int32_t)(t - lk.at) > 0) lk.at = t;
}

static void apply_config(const uint8_t *p) {
    config_t c;
    uint8_t ver = p[3], old_sf = cfg_sf();
    if (ver == R->cfg_ver) return;
    memcpy(&c, p + 4, sizeof c);
    clamp_cfg(&c);
    R->cfg = c;
    R->cfg_ver = ver;
    if (!c.stay_s) led.state = LED_OFF;
    if (cfg_sf() != old_sf || cfg_sf() != R->link_sf) {
        R->link_sf = cfg_sf();               /* "applied" goes out on the new SF: the handshake */
        lk.next_at = now + SEC(1);           /* give the house time to switch */
    }
    plat_log("config %u applied: SF%u %d..%d dBm", ver, R->link_sf, c.start_dbm, c.max_dbm);
    enqueue(M_APPLIED, 0, 0, 0, false);
}

void app_on_rx(const uint8_t *p, uint8_t len, int16_t rssi, int8_t snr4) {
    uint8_t mac[16];
    now = plat_now();
    if (lk.state != L_ACK && lk.state != L_GAP) return;          /* a late ack is still good */
    bool cfg = len == 19 && p[0] == M_ACKCFG;
    if (!cfg && !(len == 6 && p[0] == M_ACK)) { plat_log("ignored a %u-byte packet", len); return; }
    aes_cmac(key, p, len - 4, mac);
    if (memcmp(mac, p + len - 4, 4)) { plat_log("ignored a packet with a bad signature"); return; }
    msg_t m = R->q[0];
    if (p[1] != m.seq) { plat_log("ignored an ack for seq %u", p[1]); return; }

    plat_log("ack seq %u, RSSI %d dBm, SNR %d.%02d dB", m.seq, rssi, snr4 / 4, (snr4 < 0 ? -snr4 : snr4) % 4 * 25);
    plat_radio_sleep();
    lk.state = L_IDLE;
    lk.fails = 0;
    lk.offline = false;
    lk.next_at = now + MS(300);              /* the house needs a moment to listen again */
    q_remove(0);
    R->resets = 0;
    R->ack_rssi = rssi < -255 ? 255 : rssi > 0 ? 0 : (uint8_t)-rssi;
    R->ack_snr4 = snr4;
    if (lk.sf != R->link_sf) { R->link_sf = lk.sf; plat_log("staying on SF%u", lk.sf); }
    led_result(true);

    /* A door that closed while the last packet was in the air: tell the house.
       If more is waiting, that will carry the door states anyway. */
    R->house_open = lk.told;
    for (uint8_t d = 0; d < 2; d++)
        if (!R->qn && (R->house_open & ~R->doors & (1u << d))) enqueue(M_DOOR, d + 1, EV_CLOSED, 0, false);

    if (cfg) {
        apply_config(p);
        if ((p[2] & 1) && m.type != M_SWEEP) enqueue(M_SWEEP, 0, 0, SW_START, false);
    }
    if (m.type == M_SWEEP && m.phase == SW_START) {
        plat_log("sweep starts in 5 s");
        sw.t0 = now + SWEEP_LEAD; sw.slot = 0; sw.n = 0;
        lk.state = L_SWEEP_WAIT;
        lk.at = sw.t0 + SWEEP_GUARD;
    }
}

static void sweep_step(void) {
    uint8_t p[14];
    if (sw.n == SWEEP_PACKETS) {
        sw.n = 0;
        if (++sw.slot == 4) {
            plat_radio_sleep();
            lk.state = L_IDLE;
            enqueue(M_SWEEP, 0, 0, SW_DONE, false);
            lk.next_at = sw.t0 + 4 * SWEEP_SLOT + SEC(1);
            return;
        }
        plat_radio_sleep();
        lk.at = sw.t0 + sw.slot * SWEEP_SLOT + SWEEP_GUARD;
        return;
    }
    if (bz.on) { lk.at = bz.at; return; }
    int8_t dbm = SWEEP_DBM[sw.n % 5];
    build(p, M_SWEEP, sw.n, sw.slot, R->doors | (SW_PACKET << 6), dbm);
    sw.n++;
    lk.state = L_SWEEP_TX;
    lk.at = now + app_airtime(7 + sw.slot, 14) + SEC(1);
    leds_poll();
    if (!plat_radio_send(p, 14, 7 + sw.slot, dbm)) app_on_tx_fail();
}

static void link_poll(void) {
    switch (lk.state) {
    case L_IDLE:
        if (!R->qn) return;
        if (!due(lk.next_at)) break;
        if (bz.on) { need(bz.at); return; }
        start_round();
        break;
    case L_TX: case L_SWEEP_TX: if (due(lk.at)) app_on_tx_fail(); break;
    case L_ACK: if (due(lk.at)) try_failed(); break;
    case L_GAP:
        if (!due(lk.at)) break;
        if (bz.on) { lk.at = bz.at; break; }
        start_try();
        break;
    case L_SWEEP_WAIT: if (due(lk.at)) sweep_step(); break;
    }
    if (lk.state != L_IDLE) need(lk.at);
    else if (R->qn) need(lk.next_at);
}

/* ---- entry points ---- */

bool app_radio_busy(void) { return lk.state != L_IDLE; }

void app_init(retained_t *ret, const uint8_t *k) {
    R = ret;
    memset(deb, 0, sizeof deb); memset(dr, 0, sizeof dr); memset(&lk, 0, sizeof lk);
    memset(&sw, 0, sizeof sw); memset(&led, 0, sizeof led); memset(&bz, 0, sizeof bz);
    has_key = k != NULL;
    if (k) memcpy(key, k, 16);
    now = plat_now();
    uint8_t raw = plat_inputs();
    if (R->magic == MAGIC && R->sum == checksum(R) && R->qn <= QMAX && R->resets < 3) {
        R->resets++;
        stable = (raw & ~3u) | (R->doors & 3u);          /* a door that moved meanwhile still counts */
        for (uint8_t i = R->qn; i-- > 0;)
            if (R->q[i].type == M_BOOT || R->q[i].type == M_SWEEP || q_replaced(i)) q_remove(i);
        plat_log("restarted, %u messages still queued", R->qn);
    } else {
        memset(R, 0, sizeof *R);
        R->magic = MAGIC;
        R->cfg = DEFAULTS;
        R->link_sf = HOME_SF;
        stable = raw;
        R->doors = R->reported = raw & 3u;
        plat_log("fresh start, default settings");
    }
    dr[0].opened_at = dr[1].opened_at = dr[0].abandon_from = dr[1].abandon_from = checkin_at = now;
    lk.next_at = now;
    cam_done = false;
    plat_buzzer(false);
    enqueue(M_BOOT, 0, 0, 0, true);
    seal();
}

uint32_t app_poll(void) {
    now = plat_now();
    nxt = now + HOUR(1);
    inputs_poll();
    timers_poll();
    buzzer_poll();
    link_poll();
    leds_poll();
    seal();
    return nxt;
}

void app_status(void) {
    if (!R) return;                          /* USB was already in at power-up */
    plat_measure(&lk.mv, &lk.temp);
    plat_log("firmware %s, key %s, battery %u mV, %s%d.%d C", FW_VERSION, has_key ? "set" : "NOT SET", lk.mv,
             lk.temp < 0 ? "-" : "", abs(lk.temp) / 10, abs(lk.temp) % 10);
    plat_log("mail %s, package %s, inputs 0x%02X", R->doors & 1 ? "OPEN" : "closed", R->doors & 2 ? "OPEN" : "closed", plat_inputs());
    plat_log("config %u: cooldown %u/%u min, abandoned %u min, LEDs %u s, check-in %u h, buzzer 0x%02X, camera %u min",
             R->cfg_ver, R->cfg.cooldown_min[0], R->cfg.cooldown_min[1], R->cfg.abandoned_min, R->cfg.stay_s,
             R->cfg.checkin_h, R->cfg.buzzer, R->cfg.camera_min);
    plat_log("link SF%u, %d..%d dBm, %u retries, last ack -%u dBm, %u queued, seq %u",
             R->link_sf, R->cfg.start_dbm, R->cfg.max_dbm, R->cfg.retries, R->ack_rssi, R->qn, R->seq);
}
