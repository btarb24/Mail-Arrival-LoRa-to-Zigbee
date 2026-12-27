#ifndef APP_H
#define APP_H
#include "plat.h"

#define FW_VERSION "1.7"

typedef struct {                /* same order as downlink bytes 4..14, see docs/DESIGN.md */
    uint8_t cooldown_min[2];    /* 0 mail, 1 package */
    uint8_t abandoned_min;
    uint8_t stay_s;             /* LED time, 0 = LEDs off */
    uint8_t link_mode;          /* bit0 auto-SF, bit1 auto-power, bits4-6 SF-7 */
    int8_t  start_dbm;
    int8_t  max_dbm;
    uint8_t retries;
    uint8_t checkin_h;
    uint8_t buzzer;             /* bits0-1 mail/package, bits2-4 delay x0.5 s, bits5-7 pattern */
    uint8_t camera_min;
} config_t;

typedef struct {
    uint8_t type, door, event, phase, seq, tries;
} msg_t;

#define QMAX 12
typedef struct {                /* survives a reset (not a dead battery): kept in no-init RAM */
    uint32_t magic;
    config_t cfg;
    uint8_t  cfg_ver;           /* 0 = built-in defaults */
    uint8_t  seq;
    uint8_t  link_sf;
    uint8_t  doors;             /* debounced: bit0 mail open, bit1 package open */
    uint8_t  reported;          /* doors whose current opening the house was told about */
    uint8_t  house_open;        /* door bits in the last packet the house acked */
    uint8_t  ack_rssi;          /* -dBm */
    int8_t   ack_snr4;          /* dB x 4 */
    uint8_t  resets;            /* resets since the last ack */
    uint8_t  qn;
    msg_t    q[QMAX];
    uint32_t sum;
} retained_t;

/* key == NULL: no radio traffic until a key is set. ret must be no-init RAM. */
void     app_init(retained_t *ret, const uint8_t *key);
uint32_t app_poll(void);        /* do what is due; returns the tick of the next deadline */
bool     app_radio_busy(void);  /* true: don't enter Stop2 */
void     app_on_tx_done(void);
void     app_on_tx_fail(void);
void     app_on_rx_activity(bool header);
void     app_on_rx(const uint8_t *buf, uint8_t len, int16_t rssi, int8_t snr4);
void     app_status(void);
void     app_test_buzzer(uint8_t pattern);
uint32_t app_airtime(uint8_t sf, uint8_t len);   /* ticks */
#endif
