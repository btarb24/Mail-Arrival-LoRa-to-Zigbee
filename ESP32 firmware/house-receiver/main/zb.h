/* Zigbee side: a router with one custom cluster. See ATTRS in house.c for what's in it. */
#ifndef ZB_H
#define ZB_H
#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef struct { uint16_t id; uint8_t value; } zb_write_t;

void zb_start(QueueHandle_t writes);     /* edits from Home Assistant arrive on this queue as zb_write_t */
void zb_poll(void);                      /* call often from the house task: sends whatever changed */
bool zb_joined(void);
void zb_forget_network(void);            /* leave, then look for a new network to join */
#endif
