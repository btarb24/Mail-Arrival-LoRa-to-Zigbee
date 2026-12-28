#include "house.h"
#include "cmac.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

enum { M_DOOR = 1, M_CHECKIN, M_FETCH, M_BOOT, M_APPLIED, M_SWEEP, M_COLLECTED, M_ACK = 8, M_ACKCFG = 9 };
enum { EV_OPENED, EV_CLOSED, EV_ABANDONED };
enum { SW_START = 1, SW_PACKET, SW_DONE };

#define SAVE_MAGIC    0x4D484F31u
#define HOME_SF       9
#define SEC(x)        ((uint32_t)(x) * 1000u)
#define HOUR(x)       SEC((uint32_t)(x) * 3600u)
#define SF_TRIAL      SEC(30)                    /* no message on a new SF for this long: back to SF9 */
#define SWEEP_LEAD    SEC(5)
#define SWEEP_SLOT    SEC(25)
#define SWEEP_GIVE_UP SEC(180)

/* Auto power and SF. SNR stops rising at about 11 dB, so a strong link looks weaker than
   it is, and these err on the safe side. */
#define MARGIN_DB     10                         /* wanted above the weakest SNR the SF can decode */
#define WINDOW        8                          /* messages to look back over */
#define RAISE_AFTER   3
#define AUTO_STEP     3                          /* smaller changes aren't worth the extra messages */
#define AUTO_MIN_DBM  0                          /* lowest power tested in the range sweep */

static const int8_t SWEEP_DBM[5] = {14, 8, 5, 2, 0};
static const config_t DEFAULTS = {
    .mail_cooldown = 15, .pkg_cooldown = 15, .abandoned_min = 5, .stay_s = 10,
    .link_mode = 0x02 | ((HOME_SF - 7) << 4), .start_dbm = 14, .max_dbm = 22, .retries = 6,
    .checkin_h = 24, .buzzer = 0x02 | (2 << 2), .camera_min = 10,
};

saved_t H;
static uint8_t key[16];
static bool has_key, dirty;
static uint32_t last_heard, trial_at;
static bool trial;                               /* listening on a new SF, not yet confirmed */
static uint8_t listen_sf;
static struct { bool on; uint32_t t0; uint8_t n[4][5]; int32_t rssi[4][5], snr[4][5]; } sw;
static struct { int8_t v[WINDOW]; uint8_t n, next; } win;    /* SNR minus TX power, one per message */

/* ---- log line: queued, because Home Assistant gets one attribute value at a time ---- */

#define LOG_N 32
static char logq[LOG_N][STR_MAX + 1];
static uint8_t log_head, log_n;
static char log_now[STR_MAX + 1];
static uint32_t log_at;

static void ha_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void ha_log(const char *fmt, ...) {
    char s[STR_MAX + 1];
    va_list a;
    va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    house_log("%s", s);
    if (log_n == LOG_N) { log_head = (log_head + 1) % LOG_N; log_n--; }
    strcpy(logq[(log_head + log_n++) % LOG_N], s);
}

/* ---- settings ---- */

static uint8_t cfg_sf(void) { return 7 + ((H.cfg.link_mode >> 4) & 7); }
static void put_sf(config_t *c, uint8_t sf) { c->link_mode = (uint8_t)((c->link_mode & 0x0F) | ((sf - 7) << 4)); }

static void change_cfg(const config_t *c) {
    if (!memcmp(c, &H.cfg, sizeof *c)) return;
    H.cfg = *c;
    if (H.ver_sent) { H.ver = H.ver == 255 ? 1 : H.ver + 1; H.ver_sent = 0; }
    dirty = true;
}

static uint8_t lim(uint8_t v, uint8_t lo, uint8_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int8_t dbm(uint8_t raw) { int8_t v = (int8_t)raw; return v < -9 ? -9 : v > 22 ? 22 : v; }

enum {
    A_MAIL_DOOR = 0x0000, A_PKG_DOOR, A_HAS_MAIL, A_HAS_PKG, A_ONLINE, A_EVENT, A_BATT, A_OLD_TEMP,     /* 1.0 sent whole degrees */
    A_UP_RSSI, A_UP_SNR, A_DN_RSSI, A_DN_SNR, A_LINK, A_RECEIVED, A_DUP, A_MISSED, A_LOG, A_APPLIED, A_SWEEP, A_TEMP10,
    A_MAIL_COOL = 0x0100, A_PKG_COOL, A_ABANDON, A_STAY, A_CAMERA, A_CHECKIN, A_START_DBM, A_MAX_DBM, A_RETRIES,
    A_SF, A_AUTO_SF, A_AUTO_PWR, A_BZ_MAIL, A_BZ_PKG, A_BZ_DELAY, A_BZ_PATTERN, A_RUN_SWEEP,
};

static void report_again(uint16_t id);

void attr_write(uint16_t id, uint8_t v) {
    config_t c = H.cfg;
    report_again(id);                            /* Home Assistant already shows its own value: send the real one */
    switch (id) {
    case A_MAIL_COOL: c.mail_cooldown = lim(v, 0, 240); break;
    case A_PKG_COOL:  c.pkg_cooldown = lim(v, 0, 240); break;
    case A_ABANDON:   c.abandoned_min = lim(v, 0, 240); break;
    case A_STAY:      c.stay_s = lim(v, 0, 240); break;
    case A_CAMERA:    c.camera_min = lim(v, 0, 240); break;
    case A_CHECKIN:   c.checkin_h = lim(v, 0, 240); break;
    case A_RETRIES:   c.retries = lim(v, 0, 15); break;
    case A_MAX_DBM:   c.max_dbm = dbm(v); if (c.start_dbm > c.max_dbm) c.start_dbm = c.max_dbm; break;
    case A_START_DBM:
        if (c.link_mode & 2) { ha_log("starting power not changed: auto-power is on"); break; }
        c.start_dbm = dbm(v); if (c.start_dbm > c.max_dbm) c.start_dbm = c.max_dbm;
        break;
    case A_SF:
        if (c.link_mode & 1) { ha_log("SF not changed: auto-SF is on"); break; }
        put_sf(&c, lim(v, 7, 12));
        break;
    case A_AUTO_SF:   c.link_mode = (uint8_t)((c.link_mode & ~1u) | (v ? 1 : 0)); break;
    case A_AUTO_PWR:  c.link_mode = (uint8_t)((c.link_mode & ~2u) | (v ? 2 : 0)); break;
    case A_BZ_MAIL:   c.buzzer = (uint8_t)((c.buzzer & ~1u) | (v ? 1 : 0)); break;
    case A_BZ_PKG:    c.buzzer = (uint8_t)((c.buzzer & ~2u) | (v ? 2 : 0)); break;
    case A_BZ_DELAY:  c.buzzer = (uint8_t)((c.buzzer & ~0x1Cu) | (lim(v, 0, 7) << 2)); break;
    case A_BZ_PATTERN: c.buzzer = (uint8_t)((c.buzzer & ~0xE0u) | (lim(v, 0, 7) << 5)); break;
    case A_RUN_SWEEP: H.want_sweep = v != 0; dirty = true; break;
    default: return;
    }
    change_cfg(&c);
}

/* ---- auto power and SF ---- */

static int snr_floor2(uint8_t sf) { return -15 - 5 * (sf - 7); }        /* half dB: -7.5 at SF7, -2.5 per step */

static int power_needed(uint8_t sf, int worst) {        /* rounded up to a whole dB */
    int x2 = snr_floor2(sf) + 2 * (MARGIN_DB - worst);
    return x2 > 0 ? (x2 + 1) / 2 : x2 / 2;
}

static void auto_link(int snr, int8_t sent_dbm) {
    int v = snr - sent_dbm;
    win.v[win.next] = (int8_t)(v < -127 ? -127 : v > 127 ? 127 : v);
    win.next = (win.next + 1) % WINDOW;
    if (win.n < WINDOW) win.n++;
    if (!(H.cfg.link_mode & 3) || trial || H.hut_ver != H.ver || win.n < RAISE_AFTER) return;

    int worst = win.v[0];
    for (uint8_t i = 1; i < win.n; i++) if (win.v[i] < worst) worst = win.v[i];
    config_t c = H.cfg;
    uint8_t sf = cfg_sf();
    if (H.cfg.link_mode & 1) {
        int ref = H.cfg.link_mode & 2 ? 14 : c.start_dbm;
        uint8_t best = 7;
        while (best < 10 && power_needed(best, worst) > ref) best++;
        if (best < sf) while (best < sf && power_needed(best, worst) > ref - AUTO_STEP) best++;
        if (best > sf || (best < sf && win.n == WINDOW)) sf = best;
        put_sf(&c, sf);
    }
    if (H.cfg.link_mode & 2) {
        int p = power_needed(sf, worst);
        if (p < AUTO_MIN_DBM) p = AUTO_MIN_DBM;
        if (p > c.max_dbm) p = c.max_dbm;
        if (p >= c.start_dbm + AUTO_STEP || (p > c.start_dbm && p == c.max_dbm) ||
            (p <= c.start_dbm - AUTO_STEP && win.n == WINDOW)) c.start_dbm = (int8_t)p;
    }
    if (memcmp(&c, &H.cfg, sizeof c)) {
        change_cfg(&c);
        win.n = win.next = 0;
        ha_log("auto: next setting is SF%u, %d dBm", cfg_sf(), H.cfg.start_dbm);
    }
}

/* ---- sweep ---- */

static int sweep_slot(void) {                    /* 0..3 while test packets are due, else -1 */
    int32_t t = (int32_t)(plat_ms() - sw.t0);
    return sw.on && t >= 0 && t < (int32_t)(4 * SWEEP_SLOT) ? t / (int32_t)SWEEP_SLOT : -1;
}

static void sweep_finish(void) {
    int n = 0;
    if (!sw.on) return;
    sw.on = false;
    ha_log("sweep: 8 of each sent");
    for (int s = 0; s < 4; s++) {
        n += snprintf(H.sweep + n, sizeof H.sweep - (size_t)n, "%sSF%d ", s ? " " : "", 7 + s);
        for (int p = 0; p < 5; p++) {
            int k = sw.n[s][p];
            n += snprintf(H.sweep + n, sizeof H.sweep - (size_t)n, "%d", k > 8 ? 8 : k);
            if (k) ha_log("sweep SF%d %d dBm: %d heard, RSSI %d, SNR %d", 7 + s, SWEEP_DBM[p], k,
                          (int)(sw.rssi[s][p] / k), (int)(sw.snr[s][p] / k));
            else ha_log("sweep SF%d %d dBm: none heard", 7 + s, SWEEP_DBM[p]);
        }
    }
    dirty = true;
}

/* ---- messages from the hut ---- */

static void tune(uint8_t sf) { listen_sf = sf; wio_set_sf(sf); }

static bool answer(uint8_t type, uint8_t seq, uint8_t hut_ver, uint8_t phase) {
    uint8_t a[19] = {M_ACK, seq}, mac[16], n = 2;
    /* Settings never go out with a sweep message: a change of SF would clash with it. */
    bool cfg = type != M_SWEEP && (hut_ver != H.ver || type == M_FETCH || H.want_sweep);
    if (type == M_SWEEP && phase == SW_START) H.want_sweep = 0;
    if (cfg) {
        a[0] = M_ACKCFG;
        a[2] = H.want_sweep;
        a[3] = H.ver;
        memcpy(a + 4, &H.cfg, sizeof H.cfg);
        n = 15;
        H.ver_sent = 1;
    }
    aes_cmac(key, a, n, mac);
    memcpy(a + n, mac, 4);
    wio_send(a, n + 4);
    return cfg;
}

void house_packet(const uint8_t *p, uint8_t len, int rssi, int snr) {
    static const char *const DOOR[4] = {"?", "Mail", "Package", "?"};
    static const char *const EVENT[4] = {"opened", "closed", "left open", "?"};
    static const char *const TYPE[8] = {"?", "?", "Check-in", "Wake button", "Hut started", "Settings applied", "?", "?"};
    uint8_t mac[16];
    if (!has_key) { house_log("ignored a message: no key set"); return; }
    if (len != 14) { house_log("ignored a packet of %u bytes", len); return; }
    aes_cmac(key, p, 10, mac);
    if (memcmp(mac, p + 10, 4)) { house_log("ignored a packet with a wrong signature. Is the hut's key the same?"); return; }

    uint8_t type = p[0] & 15, seq = p[1], try = p[2], door = (p[3] >> 2) & 3, event = (p[3] >> 4) & 3, phase = p[3] >> 6;
    int8_t sent_dbm = (int8_t)p[5];
    if (type < M_DOOR || type > M_COLLECTED || ((type == M_DOOR || type == M_COLLECTED) && (door < 1 || door > 2))) return;
    if (type == M_SWEEP && phase == SW_PACKET) {
        int s = p[2];
        if (sw.on && s < 4 && s == sweep_slot())
            for (int i = 0; i < 5; i++) if (SWEEP_DBM[i] == sent_dbm) {
                sw.n[s][i]++; sw.rssi[s][i] += rssi; sw.snr[s][i] += snr;
            }
        last_heard = plat_ms();
        return;
    }

    bool sent_cfg = answer(type, seq, p[6], phase);              /* first of all: the hut is waiting */

    last_heard = plat_ms();
    trial = false;
    H.sf = listen_sf;
    H.online = 1;
    H.hut_ver = p[6];
    H.doors = p[3] & 3;                                          /* a retry carries the latest door states too */
    H.batt_mv = (uint16_t)(2000 + 10 * p[4]);
    H.temp = (int8_t)p[9]; H.temp_tenths = lim(p[0] >> 4, 0, 9);   /* a hut before 1.9 sends 0 tenths */
    H.up_rssi = (int16_t)rssi; H.up_snr = (int8_t)snr;
    if (p[7]) { H.dn_rssi = (int16_t)-p[7]; H.dn_snr4 = (int8_t)p[8]; }
    H.received++;
    dirty = true;

    /* A battery change restarts the numbering, so two boots can share a number. The try tells them apart. */
    bool dup = H.seen && seq == H.last_seq && !(type == M_BOOT && try <= H.last_try);
    if (dup) H.duplicates++;
    else {
        if (H.seen && type != M_BOOT && (uint8_t)(seq - H.last_seq) < 128) H.missed += (uint8_t)(seq - H.last_seq - 1);
        if (type == M_DOOR) {
            snprintf(H.event, sizeof H.event, "%s door %s", DOOR[door], EVENT[event]);
            if (event == EV_OPENED) H.has |= door & 3;           /* door 1 is bit 0, door 2 is bit 1 */
        } else if (type == M_COLLECTED) {
            snprintf(H.event, sizeof H.event, "%s collected", door == 2 ? "Packages" : DOOR[door]);
            H.has &= (uint8_t)~door;
        } else if (type == M_SWEEP) snprintf(H.event, sizeof H.event, "Sweep %s", phase == SW_START ? "started" : "finished");
        else snprintf(H.event, sizeof H.event, "%s", TYPE[type]);
        snprintf(H.link, sizeof H.link, "SF%u · %d dBm · %u %s", listen_sf, sent_dbm, try + 1u, try ? "tries" : "try");
    }
    H.seen = 1; H.last_seq = seq; H.last_try = try;

    int t = house_temp();
    if (dup) house_log("message %u again (try %u), answered", seq, try + 1u);
    else ha_log("%s #%u try%u SF%u %ddBm %d/%d %u.%02uV %s%d.%dC", H.event, seq, try + 1u, listen_sf, sent_dbm,
                rssi, snr, H.batt_mv / 1000, H.batt_mv % 1000 / 10, t < 0 ? "-" : "", abs(t) / 10, abs(t) % 10);

    if (type == M_SWEEP) {
        if (phase == SW_START) { memset(&sw, 0, sizeof sw); sw.on = true; sw.t0 = plat_ms() + SWEEP_LEAD; }
        else if (phase == SW_DONE) sweep_finish();
        return;
    }
    if (sent_cfg && p[6] != H.ver) {                             /* the hut switches as soon as it has this */
        if (cfg_sf() != listen_sf) { tune(cfg_sf()); trial = true; trial_at = plat_ms(); }
        return;
    }
    if ((H.cfg.link_mode & 1) && p[6] == H.ver && listen_sf == HOME_SF && cfg_sf() != HOME_SF) {
        config_t c = H.cfg;                                      /* the chosen SF failed and the hut fell back */
        put_sf(&c, HOME_SF);
        change_cfg(&c);
        win.n = win.next = 0;
        ha_log("auto: SF went back to 9");
    }
    if (!dup) auto_link(snr, sent_dbm);
}

/* ---- start and timers ---- */

int house_temp(void) { return H.temp * 10 + H.temp_tenths; }
void house_set_key(const uint8_t k[16]) { memcpy(key, k, 16); has_key = true; }

void house_init(const uint8_t k[16], const saved_t *saved, uint8_t random_ver) {
    has_key = dirty = trial = false;
    memset(&sw, 0, sizeof sw); memset(&win, 0, sizeof win);
    log_head = log_n = 0; log_now[0] = 0;
    if (k) house_set_key(k);
    if (saved && saved->magic == SAVE_MAGIC) { H = *saved; H.temp_tenths = lim(H.temp_tenths, 0, 9); }
    else {
        memset(&H, 0, sizeof H);
        H.magic = SAVE_MAGIC;
        H.cfg = DEFAULTS;
        H.ver = random_ver ? random_ver : 1;     /* random, so it can't match what the hut got from an erased house */
        H.sf = HOME_SF;
        strcpy(H.event, "None yet");
        dirty = true;
    }
    listen_sf = H.sf;
    last_heard = log_at = plat_ms();
    wio_init(listen_sf);
    ha_log("House receiver started, firmware " FW_VERSION);
    report_all();
}

void house_poll(void) {
    wio_poll();
    int slot = sweep_slot();
    uint8_t want = slot >= 0 ? (uint8_t)(7 + slot) : listen_sf;
    wio_set_sf(want);
    if (sw.on) {
        if ((int32_t)(plat_ms() - sw.t0) >= (int32_t)SWEEP_GIVE_UP) sweep_finish();
        return;
    }
    uint32_t quiet = plat_ms() - last_heard;
    if (trial && plat_ms() - trial_at >= SF_TRIAL) {
        trial = false;
        tune(HOME_SF);
        ha_log("nothing heard on the new SF, back to SF9");
    }
    if (H.cfg.checkin_h && quiet >= HOUR(H.cfg.checkin_h + 2u)) {
        if (H.online) { H.online = 0; dirty = true; ha_log("Nothing heard from the hut for %u hours", H.cfg.checkin_h + 2u); }
        if (listen_sf != HOME_SF) tune(HOME_SF);
    } else if (!H.cfg.checkin_h && quiet >= HOUR(26) && listen_sf != HOME_SF) tune(HOME_SF);
}

bool house_take_dirty(void) { bool d = dirty; dirty = false; return d; }

/* ---- what Zigbee sees ---- */

const attr_t ATTRS[] = {
    {A_MAIL_DOOR, T_BOOL, false}, {A_PKG_DOOR, T_BOOL, false}, {A_HAS_MAIL, T_BOOL, false}, {A_HAS_PKG, T_BOOL, false},
    {A_ONLINE, T_BOOL, false}, {A_EVENT, T_STR, false}, {A_BATT, T_U16, false}, {A_TEMP10, T_I16, false},
    {A_UP_RSSI, T_I16, false}, {A_UP_SNR, T_I8, false}, {A_DN_RSSI, T_I16, false}, {A_DN_SNR, T_I8, false},
    {A_LINK, T_STR, false}, {A_RECEIVED, T_U32, false}, {A_DUP, T_U32, false}, {A_MISSED, T_U32, false},
    {A_LOG, T_STR, false}, {A_APPLIED, T_BOOL, false}, {A_SWEEP, T_STR, false},
    {A_MAIL_COOL, T_U8, true}, {A_PKG_COOL, T_U8, true}, {A_ABANDON, T_U8, true}, {A_STAY, T_U8, true},
    {A_CAMERA, T_U8, true}, {A_CHECKIN, T_U8, true}, {A_START_DBM, T_I8, true}, {A_MAX_DBM, T_I8, true},
    {A_RETRIES, T_U8, true}, {A_SF, T_U8, true}, {A_AUTO_SF, T_BOOL, true}, {A_AUTO_PWR, T_BOOL, true},
    {A_BZ_MAIL, T_BOOL, true}, {A_BZ_PKG, T_BOOL, true}, {A_BZ_DELAY, T_U8, true}, {A_BZ_PATTERN, T_U8, true},
    {A_RUN_SWEEP, T_BOOL, true},
};
#define N_ATTRS ((int)(sizeof ATTRS / sizeof ATTRS[0]))
const int ATTR_COUNT = N_ATTRS;

uint8_t attr_get(int i, uint8_t *out) {
    int32_t v = 0;
    const char *s = NULL;
    switch (ATTRS[i].id) {
    case A_MAIL_DOOR: v = H.doors & 1; break;
    case A_PKG_DOOR:  v = H.doors >> 1 & 1; break;
    case A_HAS_MAIL:  v = H.has & 1; break;
    case A_HAS_PKG:   v = H.has >> 1 & 1; break;
    case A_ONLINE:    v = H.online; break;
    case A_EVENT:     s = H.event; break;
    case A_BATT:      v = H.batt_mv; break;
    case A_TEMP10:    v = house_temp(); break;
    case A_UP_RSSI:   v = H.up_rssi; break;
    case A_UP_SNR:    v = H.up_snr; break;
    case A_DN_RSSI:   v = H.dn_rssi; break;
    case A_DN_SNR:    v = H.dn_snr4; break;
    case A_LINK:      s = H.link; break;
    case A_RECEIVED:  v = (int32_t)H.received; break;
    case A_DUP:       v = (int32_t)H.duplicates; break;
    case A_MISSED:    v = (int32_t)H.missed; break;
    case A_LOG:       s = log_now; break;
    case A_APPLIED:   v = H.hut_ver == H.ver; break;
    case A_SWEEP:     s = H.sweep; break;
    case A_MAIL_COOL: v = H.cfg.mail_cooldown; break;
    case A_PKG_COOL:  v = H.cfg.pkg_cooldown; break;
    case A_ABANDON:   v = H.cfg.abandoned_min; break;
    case A_STAY:      v = H.cfg.stay_s; break;
    case A_CAMERA:    v = H.cfg.camera_min; break;
    case A_CHECKIN:   v = H.cfg.checkin_h; break;
    case A_START_DBM: v = H.cfg.start_dbm; break;
    case A_MAX_DBM:   v = H.cfg.max_dbm; break;
    case A_RETRIES:   v = H.cfg.retries; break;
    case A_SF:        v = cfg_sf(); break;
    case A_AUTO_SF:   v = H.cfg.link_mode & 1; break;
    case A_AUTO_PWR:  v = H.cfg.link_mode >> 1 & 1; break;
    case A_BZ_MAIL:   v = H.cfg.buzzer & 1; break;
    case A_BZ_PKG:    v = H.cfg.buzzer >> 1 & 1; break;
    case A_BZ_DELAY:  v = H.cfg.buzzer >> 2 & 7; break;
    case A_BZ_PATTERN: v = H.cfg.buzzer >> 5; break;
    case A_RUN_SWEEP: v = H.want_sweep; break;
    }
    if (ATTRS[i].type == T_STR) {
        size_t n = s ? strlen(s) : 0;
        out[0] = (uint8_t)n;
        if (n) memcpy(out + 1, s, n);
        return (uint8_t)(n + 1);
    }
    uint8_t n = ATTRS[i].type == T_U32 ? 4 : ATTRS[i].type == T_U16 || ATTRS[i].type == T_I16 ? 2 : 1;
    for (uint8_t k = 0; k < n; k++) out[k] = (uint8_t)((uint32_t)v >> (8 * k));
    return n;
}

static uint32_t sent_hash[N_ATTRS];
static bool resend[N_ATTRS];

static void report_again(uint16_t id) {
    for (int i = 0; i < N_ATTRS; i++) if (ATTRS[i].id == id) resend[i] = true;
}
void report_all(void) { for (int i = 0; i < N_ATTRS; i++) resend[i] = true; }

uint8_t report_frame(uint8_t *out, uint8_t max) {
    static uint8_t zcl_seq;
    uint8_t n = 3, v[STR_MAX + 1];
    if (log_n && (int32_t)(plat_ms() - log_at) >= 0) {          /* half a second each, so HA records every line */
        strcpy(log_now, logq[log_head]);
        log_head = (log_head + 1) % LOG_N; log_n--;
        log_at = plat_ms() + 500;
    }
    for (int i = 0; i < N_ATTRS; i++) {
        uint8_t len = attr_get(i, v);
        uint32_t h = 2166136261u;
        for (uint8_t k = 0; k < len; k++) h = (h ^ v[k]) * 16777619u;
        if (h == sent_hash[i] && !resend[i]) continue;
        if (n + 3 + len > max) continue;                         /* goes in the next frame */
        out[n++] = (uint8_t)ATTRS[i].id; out[n++] = (uint8_t)(ATTRS[i].id >> 8); out[n++] = ATTRS[i].type;
        memcpy(out + n, v, len); n += len;
        sent_hash[i] = h; resend[i] = false;
    }
    if (n == 3) return 0;
    out[0] = 0x18; out[1] = zcl_seq++; out[2] = 0x0A;            /* server to client, no default response, report */
    return n;
}
