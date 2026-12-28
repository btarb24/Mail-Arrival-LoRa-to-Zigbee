/* The real hut code (../../Wio firmware/mailbox/app.c), driven by a simulated clock, door and radio. */
#include <stdint.h>
#include <stdbool.h>
extern uint32_t now_ms;
extern uint8_t hut_in;                           /* bits as in the hut's plat.h: 1 mail door, 2 package door, 4/8 collected, 16 wake */
extern struct { bool on, fresh; uint32_t end; uint8_t b[14], sf; int8_t dbm; } air;     /* hut -> house */
void hut_boot(bool power_loss);
void hut_poll(void);
void hut_tx_done(void);
bool hut_listening(uint8_t sf);
void hut_header(void);
void hut_rx(const uint8_t *p, uint8_t len);
uint32_t airtime_ms(uint8_t sf, uint8_t len);
uint8_t hut_sf(void), hut_cfg_ver(void), hut_queue(void), hut_cooldown(void), hut_doors(void);
int8_t hut_start_dbm(void);
extern bool hut_verbose;
extern int hut_temp;
