/* House receiver: ESP32-C6 with a stock Wio-E5 mini. Wiring: hardware/house-wiring.md.
   One task does the Wio, the messages and the console; the Zigbee library has its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "house.h"
#include "zb.h"

#define WIO_UART   UART_NUM_1
#define PIN_TO_WIO 10                    /* -> 1k -> Wio RX */
#define PIN_WIO_TX 11                    /* <- 1k <- Wio TX */
#define PIN_RST    2                     /* -> 1k -> Wio RST, only ever pulled low */

static nvs_handle_t nvs;
static uint8_t key[16];
static bool has_key;

/* ---- what house.c and wio.c need ---- */

uint32_t plat_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
void plat_wio_write(const char *s) { uart_write_bytes(WIO_UART, s, strlen(s)); }
void plat_wio_reset(bool low) {
    gpio_set_level(PIN_RST, !low);       /* open drain: 1 lets it float */
    if (!low) uart_flush_input(WIO_UART);
}
void house_log(const char *fmt, ...) {
    char s[160];
    va_list a;
    va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    printf("%9.1f  %s\n", esp_timer_get_time() / 1e6, s);
}

/* ---- console: 115200 baud, on either of the board's two USB serial ports ---- */

static void save(void) {
    if (nvs_set_blob(nvs, "state", &H, sizeof H) != ESP_OK || nvs_commit(nvs) != ESP_OK) house_log("could not save to flash");
}

static void command(char *s) {
    if (!strncmp(s, "key ", 4)) {
        uint8_t k[16];
        int n = 0, end = 0;
        for (char *p = s + 4; n < 16 && sscanf(p, "%2hhx%n", &k[n], &end) == 1 && end == 2; p += 2) n++;
        if (n != 16 || strlen(s) != 36) { printf("The key must be 32 hex digits\n"); return; }
        if (nvs_set_blob(nvs, "key", k, 16) != ESP_OK || nvs_commit(nvs) != ESP_OK) { printf("Could not save the key\n"); return; }
        memcpy(key, k, 16);
        has_key = true;
        house_set_key(key);
        printf("Key saved\n");
    } else if (!strcmp(s, "status")) {
        printf("firmware %s, key %s, Wio %s, Zigbee %s\n", FW_VERSION, has_key ? "set" : "NOT SET",
               wio_ok() ? "OK" : "NOT ANSWERING", zb_joined() ? "joined" : "not joined");
        int t = house_temp();
        printf("hut %s, last event: %s, battery %u mV, %s%d.%d C, SF%u\n", H.online ? "online" : "not heard", H.event, H.batt_mv,
               t < 0 ? "-" : "", abs(t) / 10, abs(t) % 10, H.sf);
        printf("mail door %s, package door %s, has mail %s, has packages %s\n", H.doors & 1 ? "open" : "closed", H.doors & 2 ? "open" : "closed",
               H.has & 1 ? "yes" : "no", H.has & 2 ? "yes" : "no");
        printf("settings v%u (hut has v%u), received %lu, repeats %lu, missed %lu\n", H.ver, H.hut_ver,
               (unsigned long)H.received, (unsigned long)H.duplicates, (unsigned long)H.missed);
    } else if (!strcmp(s, "pair")) {
        printf("Leaving the Zigbee network\n");
        zb_forget_network();
    } else if (!strcmp(s, "restart")) {
        save();
        esp_restart();
    } else if (*s) printf("Commands: status, key <32 hex digits>, pair, restart\n");
}

static void console_byte(char *line, size_t *n, char ch) {
    if (ch == '\r' || ch == '\n') { line[*n] = 0; *n = 0; command(line); }
    else if (*n < 79) line[(*n)++] = ch;
}

static void console_poll(void) {
    static char a[80], b[80];
    static size_t na, nb;
    char ch;
    while (uart_read_bytes(UART_NUM_0, &ch, 1, 0) == 1) console_byte(a, &na, ch);
    while (usb_serial_jtag_read_bytes(&ch, 1, 0) == 1) console_byte(b, &nb, ch);
}

/* ---- main task ---- */

static void wio_read(void) {
    static char line[160];
    static size_t n;
    char ch;
    TickType_t wait = pdMS_TO_TICKS(10);
    while (uart_read_bytes(WIO_UART, &ch, 1, wait) == 1) {
        wait = 0;
        if (ch == '\r' || ch == '\n') { line[n] = 0; if (n) wio_line(line); n = 0; }
        else if (n < sizeof line - 1) line[n++] = ch;
    }
}

void app_main(void) {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    ESP_ERROR_CHECK(nvs_open("house", NVS_READWRITE, &nvs));

    gpio_set_level(PIN_RST, 1);          /* floating before it becomes an output */
    gpio_config_t rst = {.pin_bit_mask = 1ULL << PIN_RST, .mode = GPIO_MODE_OUTPUT_OD};
    ESP_ERROR_CHECK(gpio_config(&rst));

    uart_config_t u = {.baud_rate = 9600, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                       .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
    ESP_ERROR_CHECK(uart_driver_install(WIO_UART, 1024, 512, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(WIO_UART, &u));
    ESP_ERROR_CHECK(uart_set_pin(WIO_UART, PIN_TO_WIO, PIN_WIO_TX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    usb_serial_jtag_driver_config_t j = {.tx_buffer_size = 256, .rx_buffer_size = 256};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&j));

    size_t len = sizeof key;
    has_key = nvs_get_blob(nvs, "key", key, &len) == ESP_OK && len == sizeof key;
    static saved_t saved;
    len = sizeof saved;
    bool ok = nvs_get_blob(nvs, "state", &saved, &len) == ESP_OK && len == sizeof saved;
    house_init(has_key ? key : NULL, ok ? &saved : NULL, (uint8_t)(1 + esp_random() % 255));
    if (!has_key) house_log("No key yet: type \"key\" and the 32 digits from hut.key");

    QueueHandle_t writes = xQueueCreate(32, sizeof(zb_write_t));
    zb_start(writes);
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    for (;;) {
        zb_write_t w;
        wio_read();                      /* waits up to 10 ms, so the loop doesn't spin */
        while (xQueueReceive(writes, &w, 0) == pdTRUE) attr_write(w.id, w.value);
        house_poll();
        if (house_take_dirty()) save();
        zb_poll();
        console_poll();
        esp_task_wdt_reset();
    }
}
