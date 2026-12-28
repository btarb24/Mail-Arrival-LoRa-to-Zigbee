/* Drives the stock Wio-E5 mini over its AT commands: setup, listen, send, and recovery.
   No hardware access here, so it also runs in test/sim.c on a PC. Times are in ms. */
#ifndef WIO_H
#define WIO_H
#include <stdint.h>
#include <stdbool.h>

void wio_init(uint8_t sf);                       /* resets the Wio and sets it up */
void wio_line(const char *line);                 /* one line from the Wio, without CR/LF */
void wio_poll(void);
void wio_set_sf(uint8_t sf);                     /* takes effect once any send is finished */
void wio_send(const uint8_t *p, uint8_t len);    /* on the current SF; goes back to listening afterwards */
bool wio_ok(void);                               /* set up and answering */

/* provided by house.c */
void house_packet(const uint8_t *p, uint8_t len, int rssi, int snr);

/* provided by main.c, or by the test */
uint32_t plat_ms(void);
void plat_wio_write(const char *s);
void plat_wio_reset(bool low);                   /* true pulls RST low, false lets it float */
void house_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#endif
