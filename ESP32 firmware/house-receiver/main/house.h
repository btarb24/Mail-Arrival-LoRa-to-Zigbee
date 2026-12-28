/* What the house does with the hut's messages, and the values Home Assistant sees.
   No hardware access here, so it also runs in test/sim.c on a PC.
   The behaviour is specified in docs/DESIGN.md. */
#ifndef HOUSE_H
#define HOUSE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "wio.h"

#define FW_VERSION "1.1"

typedef struct {                /* same order as downlink bytes 4..14 */
    uint8_t mail_cooldown, pkg_cooldown, abandoned_min, stay_s;
    uint8_t link_mode;          /* bit0 auto-SF, bit1 auto-power, bits4-6 SF-7 */
    int8_t  start_dbm, max_dbm;
    uint8_t retries, checkin_h;
    uint8_t buzzer;             /* bits0-1 mail/package, bits2-4 delay x0.5 s, bits5-7 pattern */
    uint8_t camera_min;
} config_t;

typedef struct {                /* kept in flash through restarts; change SAVE_MAGIC with it */
    uint32_t magic;
    config_t cfg;
    uint8_t  ver, ver_sent;     /* config version 1..255, and whether the hut may have seen it */
    uint8_t  hut_ver;           /* version the hut last reported */
    uint8_t  sf;                /* SF the hut was last heard on */
    uint8_t  seen, last_seq, last_try, doors, has;      /* doors and has: bit0 mail, bit1 package */
    uint8_t  online, want_sweep;
    uint16_t batt_mv;
    int8_t   temp, up_snr, dn_snr4;                     /* temp: whole °C, rounded down */
    uint8_t  temp_tenths;       /* added in 1.1 in a gap, so the layout is still 1.0's */
    int16_t  up_rssi, dn_rssi;
    uint32_t received, duplicates, missed;
    char     event[24], link[32], sweep[48];
} saved_t;

extern saved_t H;
_Static_assert(offsetof(saved_t, temp_tenths) == 31 && offsetof(saved_t, up_rssi) == 32, "saved_t moved: change SAVE_MAGIC");

int  house_temp(void);          /* 0.1 °C */
void house_init(const uint8_t key[16], const saved_t *saved, uint8_t random_ver);   /* key and saved may be NULL */
void house_set_key(const uint8_t key[16]);
void house_poll(void);
bool house_take_dirty(void);    /* true once after something worth saving changed */

/* Attributes of the Zigbee cluster. The IDs are repeated in the Home Assistant quirk. */
enum { T_BOOL = 0x10, T_U8 = 0x20, T_U16 = 0x21, T_U32 = 0x23, T_I8 = 0x28, T_I16 = 0x29, T_STR = 0x42 };
#define STR_MAX 64
typedef struct { uint16_t id; uint8_t type; bool writable; } attr_t;
extern const attr_t ATTRS[];
extern const int ATTR_COUNT;
uint8_t attr_get(int i, uint8_t *out);                  /* as sent over Zigbee; returns the length, at most STR_MAX + 1 */
void    attr_write(uint16_t id, uint8_t value);         /* an edit from Home Assistant */

/* Reports. frame() fills in one Zigbee "report attributes" frame with whatever changed; 0 = nothing to send. */
void    report_all(void);
uint8_t report_frame(uint8_t *out, uint8_t max);
#endif
