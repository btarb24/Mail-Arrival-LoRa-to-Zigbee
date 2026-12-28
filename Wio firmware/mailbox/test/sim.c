/* Runs app.c against a simulated house, door and clock. Build and run: make test */
#include "../app.h"
#include "../cmac.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

static uint32_t T;
static uint8_t in, verbose;
static const uint8_t KEY[16] = {0x2b,0x7e,0x15,0x16,0x28,0xae,0xd2,0xa6,0xab,0xf7,0x15,0x88,0x09,0xcf,0x4f,0x3c};
static retained_t ret;

/* radio and house */
static struct { bool on; uint32_t at; uint8_t b[14], sf; int8_t dbm; } tx;
static struct { bool on; uint32_t hdr, at; uint8_t b[19], len, sf; bool hdr_done; } dn;
static bool listening, asleep = true, buzzer, yl, gl, cam;
static int loss_up, loss_dn, garbage;                 /* percent */
static struct {
    bool up, seen; uint8_t sf, last, ver, send_cfg, cmd; config_t cfg;
    bool has[2], open[2];
    int n[8], events, dup, sweep_pkts, sweep_done, up_total;
    char log[64][24]; int nlog;
    uint32_t sf_until; uint8_t sf_prev;
    uint32_t sweep_t0; bool sweeping;
    uint32_t last_rx;
} H;
static int fails, n_tx, buzz_ticks, cam_flashes, cam_ticks, y_ticks, g_ticks; static uint32_t tx_ticks;
#define CHECK(c) do { if (!(c)) { fails++; printf("  FAIL line %d: %s  (t=%.1f s)\n", __LINE__, #c, T / 1024.0); } } while (0)

uint32_t plat_now(void) { return T; }
uint8_t plat_inputs(void) { return in; }
void plat_leds(bool y, bool g, bool c) { if (c && tx.on) { fails++; printf("  FAIL camera LED on during TX\n"); }
    if (c && !cam) cam_flashes++; yl = y; gl = g; cam = c; }
void plat_buzzer(bool on) { if (on && tx.on) { fails++; printf("  FAIL buzzer started during TX\n"); } buzzer = on; }
void plat_measure(uint16_t *mv, int16_t *c) { *mv = 3650; *c = -123; }
uint32_t plat_random(void) { return (uint32_t)rand(); }
void plat_log(const char *f, ...) {
    if (!verbose) return;
    va_list a; va_start(a, f); printf("  %9.2f  ", T / 1024.0); vprintf(f, a); puts(""); va_end(a);
}
bool plat_radio_send(const uint8_t *b, uint8_t len, uint8_t sf, int8_t dbm) {
    if (len != 14 || tx.on) { fails++; printf("  FAIL bad send\n"); }
    if (buzzer) { fails++; printf("  FAIL TX during buzzer\n"); }
    if (cam) { fails++; printf("  FAIL TX started with the camera LED on\n"); }
    memcpy(tx.b, b, 14); tx.sf = sf; tx.dbm = dbm; tx.on = true; tx.at = T + app_airtime(sf, 14);
    tx_ticks += app_airtime(sf, 14);
    listening = false; asleep = false; n_tx++;
    return true;
}
void plat_radio_listen(void) { listening = true; }
void plat_radio_sleep(void) { listening = false; asleep = true; dn.on = false; }

static void note(const char *s) { if (H.nlog < 64) snprintf(H.log[H.nlog++], 24, "%s", s); H.events++; }

static uint8_t house_sf(void) {
    if (H.sweeping) {
        int32_t t = (int32_t)(T - H.sweep_t0);
        if (t >= (int32_t)SEC(100)) H.sweeping = false;
        else if (t >= 0) return 7 + t / SEC(25);
    }
    if (H.sf_prev && (int32_t)(T - H.sf_until) >= 0) { H.sf = 9; H.sf_prev = 0; }
    if (T - H.last_rx > HOUR(26)) H.sf = 9;
    return H.sf;
}

static void house_rx(void) {
    static const char *D[3] = {"-", "mail", "pkg"}, *E[4] = {"opened", "closed", "abandoned", "?"};
    uint8_t mac[16], *p = tx.b;
    char s[24];
    if (!H.up || tx.sf != house_sf() || rand() % 100 < loss_up) return;
    aes_cmac(KEY, p, 10, mac);
    CHECK(!memcmp(mac, p + 10, 4));
    CHECK((int8_t)p[9] * 10 + (p[0] >> 4) == -123);              /* temperature: whole degrees + tenths */
    p[0] &= 15;
    H.last_rx = T; H.up_total++;
    if (p[0] == 6 && (p[3] >> 6) == 2) { H.sweep_pkts++; return; }
    if (p[0] == 4 && !(H.seen && p[1] == H.last)) H.seen = false;
    if (H.sf_prev) H.sf_prev = 0;                                /* heard on the new SF: commit */
    int d = (p[3] >> 2) & 3;
    if (H.seen && p[1] == H.last) H.dup++;
    else {
        H.n[p[0]]++;
        H.open[0] = p[3] & 1; H.open[1] = p[3] >> 1 & 1;
        if (p[0] == 1) { if (!((p[3] >> 4) & 3)) H.has[d - 1] = true; snprintf(s, 24, "%s %s", D[d], E[(p[3] >> 4) & 3]); note(s); }
        else if (p[0] == 7) { H.has[d - 1] = false; snprintf(s, 24, "%s collected", D[d]); note(s); }
        else if (p[0] == 4) note("boot"); else if (p[0] == 2) note("checkin");
        if (p[0] == 6) { H.cmd = 0; if (p[3] >> 6 == 3) H.sweep_done++; }
    }
    if (p[0] == 6 && (p[3] >> 6) == 1) { H.sweeping = true; H.sweep_t0 = T + MS(400) + SEC(5); }
    H.seen = true; H.last = p[1];

    bool cfg = p[6] != H.ver || p[0] == 3 || H.cmd;
    memset(dn.b, 0, 19);
    dn.b[0] = cfg ? 9 : 8; dn.b[1] = p[1];
    dn.len = 2;
    if (cfg) { dn.b[2] = H.cmd; dn.b[3] = H.ver; memcpy(dn.b + 4, &H.cfg, 11); dn.len = 15; }
    aes_cmac(KEY, dn.b, dn.len, mac); memcpy(dn.b + dn.len, mac, 4); dn.len += 4;
    dn.sf = tx.sf; dn.on = rand() % 100 >= loss_dn; dn.hdr_done = false;
    if (rand() % 100 < garbage) dn.b[rand() % dn.len] ^= 1 << rand() % 8;
    uint32_t lat = MS(250 + rand() % 500);
    dn.hdr = T + lat + app_airtime(dn.sf, 0); dn.at = T + lat + app_airtime(dn.sf, dn.len);
    uint8_t want = 7 + ((H.cfg.link_mode >> 4) & 7);
    if (cfg && want != H.sf) { H.sf_prev = H.sf; H.sf = want; H.sf_until = T + SEC(30); }
}

static void run(uint32_t ticks) {
    uint32_t end = T + ticks;
    int spin = 0;
    for (;;) {
        uint32_t t = app_poll();
        if (T == end) return;
        if ((int32_t)(t - T) <= 0) { if (++spin > 50) { printf("  FAIL poll spins\n"); exit(1); } continue; }
        spin = 0;
        if (t - T > SEC(16)) t = T + SEC(16);
        if ((int32_t)(t - end) > 0) t = end;
        if (tx.on && (int32_t)(t - tx.at) > 0) t = tx.at;
        if (dn.on && !dn.hdr_done && (int32_t)(t - dn.hdr) > 0) t = dn.hdr;
        if (dn.on && (int32_t)(t - dn.at) > 0) t = dn.at;
        if (buzzer) buzz_ticks += t - T;
        if (yl) y_ticks += t - T;
        if (gl) g_ticks += t - T;
        if (cam) cam_ticks += t - T;
        T = t;
        if (tx.on && T == tx.at) { tx.on = false; house_rx(); app_on_tx_done(); }
        if (dn.on && !dn.hdr_done && T >= dn.hdr) { dn.hdr_done = true; if (listening) app_on_rx_activity(true); }
        if (dn.on && T >= dn.at) { dn.on = false; if (listening) app_on_rx(dn.b, dn.len, -84, 38); }
    }
}
static void set(uint8_t bit, bool v) { if (v) in |= bit; else in &= ~bit; }
static void press(uint8_t bit) { set(bit, 1); run(MS(200)); set(bit, 0); run(MS(300)); }
static void reboot(bool power_loss) {
    if (power_loss) memset(&ret, 0xA5, sizeof ret);
    tx.on = dn.on = listening = buzzer = false;
    app_init(&ret, KEY);
}
static void start(const char *name) {
    printf("%s\n", name);
    memset(&H, 0, sizeof H); H.up = true; H.sf = 9; H.last_rx = T;
    H.ver = 0;
    H.cfg = (config_t){{15, 15}, 5, 10, 0x23, 14, 22, 6, 24, 0x0A, 10};
    in = 0; loss_up = loss_dn = garbage = 0; n_tx = buzz_ticks = cam_flashes = cam_ticks = y_ticks = g_ticks = 0; tx_ticks = 0;
    reboot(true);
    run(SEC(30));
    CHECK(H.n[4] == 1);
}
static bool log_is(const char *want) {
    char b[1024] = ""; for (int i = 0; i < H.nlog; i++) { if (i) strcat(b, ","); strcat(b, H.log[i]); }
    if (strcmp(b, want)) { printf("  got: %s\n want: %s\n", b, want); return false; }
    return true;
}

static bool q_is(const char *want) {         /* messages waiting about the package door or mail door */
    static const char *E[3] = {"opened", "closed", "abandoned"};
    char b[200] = "";
    for (int i = 0; i < ret.qn; i++) if (ret.q[i].door) { if (*b) strcat(b, " "); strcat(b, ret.q[i].type == 7 ? "collected" : E[ret.q[i].event]); }
    if (strcmp(b, want)) printf("  queue: %s, want: %s\n", b, want);
    return !strcmp(b, want);
}

int main(int argc, char **argv) {
    (void)argv; verbose = argc > 1;
    static const uint8_t m[40] = {0x6b,0xc1,0xbe,0xe2,0x2e,0x40,0x9f,0x96,0xe9,0x3d,0x7e,0x11,0x73,0x93,0x17,0x2a,
        0xae,0x2d,0x8a,0x57,0x1e,0x03,0xac,0x9c,0x9e,0xb7,0x6f,0xac,0x45,0xaf,0x8e,0x51,0x30,0xc8,0x1c,0x46,0xa3,0x5c,0xe4,0x11};
    static const uint8_t v0[4] = {0xbb,0x1d,0x69,0x29}, v16[4] = {0x07,0x0a,0x16,0xb4}, v40[4] = {0xdf,0xa6,0x67,0x47};
    uint8_t mac[16];
    puts("AES-CMAC, RFC 4493 vectors");
    aes_cmac(KEY, m, 0, mac);  CHECK(!memcmp(mac, v0, 4));
    aes_cmac(KEY, m, 16, mac); CHECK(!memcmp(mac, v16, 4));
    aes_cmac(KEY, m, 40, mac); CHECK(!memcmp(mac, v40, 4));
    CHECK(app_airtime(9, 14) > MS(180) && app_airtime(9, 14) < MS(190));
    CHECK(sizeof(config_t) == 11);

    start("carrier delivers, then Bill collects");
    set(IN_MAIL_OPEN, 1); run(SEC(8)); CHECK(H.has[0] && H.open[0]); CHECK(gl);
    set(IN_MAIL_OPEN, 0); run(SEC(60)); CHECK(!H.open[0] && !yl && !gl); CHECK(buzz_ticks == 0);
    set(IN_MAIL_OPEN, 1); run(SEC(4)); press(IN_MAIL_BTN); run(SEC(5));
    CHECK(!H.has[0]);
    set(IN_MAIL_OPEN, 0); run(SEC(1)); set(IN_MAIL_OPEN, 1); run(SEC(1)); set(IN_MAIL_OPEN, 0); run(SEC(60)); /* bounce */
    CHECK(!H.has[0]);
    set(IN_MAIL_OPEN, 1); run(SEC(5)); set(IN_MAIL_OPEN, 0); run(SEC(20));
    CHECK(H.has[0]);                                             /* cooldown was ended by "collected" */
    CHECK(log_is("boot,mail opened,mail closed,mail collected,mail closed,mail opened,mail closed"));

    start("cooldown");
    for (int i = 0; i < 5; i++) { set(IN_MAIL_OPEN, 1); run(SEC(5)); set(IN_MAIL_OPEN, 0); run(SEC(55)); }
    CHECK(H.n[1] == 2);
    run(MIN(15)); set(IN_MAIL_OPEN, 1); run(SEC(5)); set(IN_MAIL_OPEN, 0); run(SEC(20)); CHECK(H.n[1] == 4);
    set(IN_PKG_OPEN, 1); run(SEC(5)); CHECK(H.has[1]); set(IN_PKG_OPEN, 0); run(SEC(20));

    start("quick open and close: both arrive, in order; package chirp and camera LED");
    set(IN_PKG_OPEN, 1); run(MS(150)); set(IN_PKG_OPEN, 0); run(SEC(20));
    CHECK(log_is("boot,pkg opened,pkg closed")); CHECK(buzz_ticks > (int)MS(190) && buzz_ticks < (int)MS(210));
    CHECK(H.has[1] && !H.open[1]);

    start("door left open: abandoned after 5 min, camera LED stops after 10 min");
    set(IN_PKG_OPEN, 1); run(MIN(20));
    CHECK(log_is("boot,pkg opened,pkg abandoned")); CHECK(cam_flashes >= 599 && cam_flashes <= 601); CHECK(!cam);
    CHECK(cam_ticks > (int)SEC(298) && cam_ticks < (int)SEC(302));
    set(IN_PKG_OPEN, 0); run(SEC(20)); CHECK(!H.open[1]);

    start("package door with the house offline: no buzzer or camera LED while sending, flashing carries on");
    H.up = false; set(IN_PKG_OPEN, 1); run(MIN(1));
    CHECK(n_tx > 7 && buzz_ticks > (int)MS(190) && buzz_ticks < (int)MS(210));
    CHECK(cam_flashes >= 55 && cam_ticks > (int)SEC(26) && cam_ticks < (int)SEC(30));
    run(MIN(11)); CHECK(!cam); set(IN_PKG_OPEN, 0);

    start("suppressed opening that is then left open");
    set(IN_MAIL_OPEN, 1); run(SEC(5)); set(IN_MAIL_OPEN, 0); run(SEC(20)); set(IN_MAIL_OPEN, 1); run(MIN(6));
    set(IN_MAIL_OPEN, 0); run(SEC(20));
    CHECK(log_is("boot,mail opened,mail closed,mail abandoned,mail closed"));

    start("house down for two days: nothing is lost, order kept");
    H.up = false; n_tx = 0; tx_ticks = 0;
    set(IN_MAIL_OPEN, 1); run(SEC(10)); press(IN_MAIL_BTN); set(IN_MAIL_OPEN, 0); run(SEC(60));
    set(IN_PKG_OPEN, 1); run(SEC(10)); set(IN_PKG_OPEN, 0); run(SEC(40));
    int fast = n_tx; run(HOUR(48));
    printf("  %d sends in the first 2 min, then %d in 48 h (%.0f s on air)\n", fast, n_tx - fast, tx_ticks / 1024.0);
    CHECK(n_tx - fast < 60);
    H.up = true; run(HOUR(4));
    CHECK(H.has[1] && !H.has[0]);
    H.nlog = H.nlog > 5 ? 5 : H.nlog;
    CHECK(log_is("boot,mail collected,mail closed,pkg opened,pkg closed"));

    start("collected clears that door's earlier messages only");
    H.up = false;
    set(IN_PKG_OPEN, 1); run(SEC(5)); set(IN_PKG_OPEN, 0); run(MIN(1));      /* pkg opened is in flight or waiting */
    set(IN_MAIL_OPEN, 1); run(SEC(5)); set(IN_MAIL_OPEN, 0); run(SEC(5)); set(IN_MAIL_OPEN, 1); run(MIN(6));
    set(IN_MAIL_OPEN, 0); run(SEC(5)); CHECK(ret.qn == 4);
    press(IN_MAIL_BTN); run(MIN(2)); CHECK(ret.qn == 3);
    H.up = true; run(HOUR(1)); CHECK(H.has[1] && !H.has[0]);
    CHECK(log_is("boot,pkg opened,pkg closed,mail collected"));

    start("Bill's rules, house offline: 0:00 open, 5:10 closed, 5:20 open ... never more than 2 waiting");
    H.up = false;
    for (int i = 0; i < 3; i++) {
        set(IN_PKG_OPEN, 1); run(MIN(1)); CHECK(q_is("opened"));
        run(MIN(4) + SEC(5)); CHECK(q_is("opened abandoned"));
        run(MIN(1)); set(IN_PKG_OPEN, 0); run(MIN(1)); CHECK(q_is("opened closed"));
    }
    set(IN_PKG_OPEN, 1); run(MIN(6)); CHECK(q_is("opened abandoned"));
    press(IN_PKG_BTN); run(MIN(1)); CHECK(q_is("collected"));
    run(MIN(3)); CHECK(q_is("collected"));                       /* the abandoned timer started again */
    run(MIN(2)); CHECK(q_is("collected abandoned"));
    set(IN_PKG_OPEN, 0); run(MIN(1)); CHECK(q_is("collected closed"));
    set(IN_MAIL_OPEN, 1); run(MIN(1)); CHECK(ret.qn == 3);       /* the other door is left alone */
    H.up = true; run(HOUR(1)); CHECK(log_is("boot,pkg collected,pkg closed,mail opened,mail abandoned"));
    CHECK(H.open[0] && !H.open[1] && H.has[0] && !H.has[1]);

    start("offline, collected, and the door bounces as it shuts: still collected");
    H.up = false; set(IN_MAIL_OPEN, 1); run(MIN(1)); press(IN_MAIL_BTN); run(MIN(1));
    set(IN_MAIL_OPEN, 0); run(SEC(1)); set(IN_MAIL_OPEN, 1); run(SEC(1)); set(IN_MAIL_OPEN, 0); run(MIN(1));
    CHECK(q_is("collected closed")); H.up = true; run(HOUR(1)); CHECK(!H.has[0] && !H.open[0]);

    start("cooldown is back once the house answers");
    H.up = false;
    for (int i = 0; i < 4; i++) { set(IN_MAIL_OPEN, 1); run(SEC(20)); set(IN_MAIL_OPEN, 0); run(SEC(40)); }
    H.up = true; run(MIN(5)); CHECK(log_is("boot,mail opened,mail closed"));
    set(IN_MAIL_OPEN, 1); run(SEC(20)); set(IN_MAIL_OPEN, 0); run(SEC(40)); CHECK(H.n[1] == 2);

    start("collected restarts the abandoned timer, house online");
    set(IN_MAIL_OPEN, 1); run(MIN(4)); press(IN_MAIL_BTN); run(MIN(4)); CHECK(log_is("boot,mail opened,mail collected"));
    run(MIN(2)); CHECK(log_is("boot,mail opened,mail collected,mail abandoned"));

    start("collected while its opened message is still in the air");
    H.up = false; set(IN_MAIL_OPEN, 1); run(MS(300)); press(IN_MAIL_BTN); set(IN_MAIL_OPEN, 0); run(SEC(50));
    CHECK(ret.qn == 2 && ret.q[0].type == 7);
    H.up = true; run(MIN(10)); CHECK(!H.has[0] && !H.open[0] && ret.qn == 0);

    start("yellow blinks when nobody answers; wake button fetches settings");
    H.up = false; press(IN_WAKE_BTN); y_ticks = 0; run(SEC(40)); CHECK(!gl && !yl);
    H.up = true; H.ver = 7; H.cfg.cooldown_min[0] = 0; H.cfg.stay_s = 3;
    press(IN_WAKE_BTN); run(SEC(20)); CHECK(ret.cfg_ver == 7 && ret.cfg.cooldown_min[0] == 0 && H.n[5] == 1);
    press(IN_WAKE_BTN); run(SEC(20)); CHECK(H.n[5] == 1 && H.n[3] == 2);

    start("spreading factor change, then a house that lost it");
    H.ver = 3; H.cfg.link_mode = 0x03; press(IN_WAKE_BTN); run(SEC(30));
    CHECK(ret.link_sf == 7 && H.sf == 7 && H.n[5] == 1);
    set(IN_MAIL_OPEN, 1); run(SEC(5)); CHECK(H.has[0] && H.dup == 0); set(IN_MAIL_OPEN, 0); run(SEC(20));
    H.sf = 9; press(IN_MAIL_BTN); run(SEC(60)); CHECK(!H.has[0] && ret.link_sf == 9);

    start("SF handshake with the ack lost");
    for (int k = 0; k < 40; k++) {
        H.ver++; H.cfg.link_mode = 0x03 | ((k % 4) << 4); loss_dn = loss_up = 50;
        press(IN_WAKE_BTN); run(MIN(3)); loss_dn = loss_up = 0; press(IN_WAKE_BTN); run(MIN(12)); 
        press(IN_WAKE_BTN); run(MIN(2));
        CHECK(ret.link_sf == H.sf); CHECK(ret.cfg_ver == H.ver); CHECK(ret.qn == 0);
    }

    start("sweep");
    H.cmd = 1; press(IN_WAKE_BTN); run(SEC(60)); set(IN_MAIL_OPEN, 1); run(SEC(120)); set(IN_MAIL_OPEN, 0); run(SEC(30));
    CHECK(H.sweep_pkts == 160); CHECK(H.sweep_done == 1); CHECK(H.has[0] && !H.open[0]); CHECK(ret.qn == 0);

    start("daily check-in, a quiet year");
    H.nlog = 0; n_tx = 0; tx_ticks = 0; y_ticks = 0;
    for (int d = 0; d < 365; d++) run(HOUR(24));
    printf("  %d check-ins, %d sends\n", H.n[2], n_tx); CHECK(H.n[2] == 365 && n_tx == 365 && y_ticks == 0);

    start("reset with messages queued, and a crash loop");
    H.up = false; set(IN_MAIL_OPEN, 1); run(SEC(3)); reboot(false); run(SEC(1)); H.up = true; run(SEC(60));
    CHECK(H.has[0]); CHECK(H.n[4] == 2);
    H.up = false; for (int i = 0; i < 6; i++) { reboot(false); run(SEC(1)); }
    CHECK(ret.resets < 3); H.up = true; run(SEC(60)); CHECK(ret.resets == 0 && ret.qn == 0);

    start("an evening of testing: every button press must show something");
    H.cfg.stay_s = 10;
    for (int i = 0; i < 240; i++) {
        uint8_t b = i % 3 == 0 ? IN_WAKE_BTN : i % 3 == 1 ? IN_MAIL_BTN : IN_PKG_BTN;
        int before = H.up_total; y_ticks = 0;
        press(b); run(SEC(40));
        if (y_ticks == 0 || H.up_total == before) { printf("  FAIL press %d: LED %d, sent %d\n", i + 1, y_ticks, H.up_total - before); fails++; }
    }

    start("random doors, buttons, loss, corruption, resets (seeded)");
    int checked = 0, most = 0, most_all = 0;
    for (int seed = 1; seed <= 3000; seed++) {
        srand(seed); memset(&H, 0, sizeof H); H.up = true; H.sf = 9; H.last_rx = T;
        H.cfg = (config_t){{15, 15}, 5, 10, 0x23, 14, 22, 6, 24, 0x0B, 10};
        in = 0; loss_up = loss_dn = garbage = 0; reboot(true); run(SEC(20));
        loss_up = rand() % 60; loss_dn = rand() % 60; garbage = rand() % 20;
        bool want[2] = {false, false}, wiped = false;            /* 3 resets without an answer: starts afresh */
        for (int i = 0; i < 60; i++) {
            int d = rand() & 1; uint8_t o = 1 << d;
            if (rand() % 12 == 0) H.up = !H.up;
            if (rand() % 25 == 0) { if (ret.resets >= 3 && ret.qn) wiped = true; reboot(false); run(MS(500)); }
            int wait[3] = {0};
            for (int k = app_radio_busy() ? 1 : 0; k < ret.qn; k++) wait[ret.q[k].door]++;
            if (wait[1] > most) most = wait[1];
            if (wait[2] > most) most = wait[2];
            if (ret.qn > most_all) most_all = ret.qn;
            int before = ret.reported & o;
            if (rand() % 3) {
                bool was = in & o; set(o, !was); run(MS(30));
                if (!was && !before && (ret.reported & o)) want[d] = true;
            } else if (in & o) { press(IN_MAIL_BTN << d); want[d] = false; }
            run(rand() % 4 ? MS(rand() % 5000) : SEC(rand() % 1200));
        }
        H.up = true; loss_up = loss_dn = garbage = 0; run(HOUR(4)); set(3, 0); run(HOUR(1));
        if (!wiped) checked++;
        if (!wiped && (H.has[0] != want[0] || H.has[1] != want[1] || H.open[0] || H.open[1] || ret.qn)) {
            fails++; printf("  FAIL seed %d: has %d%d want %d%d open %d%d queued %d\n", seed, H.has[0], H.has[1], want[0], want[1], H.open[0], H.open[1], ret.qn);
        }
    }
    printf("  %d runs checked, most waiting: %d for one door, %d in total\n", checked, most, most_all); CHECK(most <= 3 && most_all < QMAX);
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails != 0;
}
