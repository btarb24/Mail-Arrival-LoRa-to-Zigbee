#ifndef RADIO_H
#define RADIO_H
#include <stdint.h>
#include <stdbool.h>
void radio_boot(void);          /* put the radio to sleep after a reset */
bool radio_irq_pending(void);
void radio_service(void);       /* call from the main loop when an interrupt is pending */
#endif
