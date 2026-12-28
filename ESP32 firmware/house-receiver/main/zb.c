#include "zb.h"
#include "house.h"
#include <string.h>
#include "esp_check.h"
#include "esp_timer.h"
#include "esp_zigbee_core.h"
#include "aps/esp_zigbee_aps.h"

#define ENDPOINT      1
#define CLUSTER       0xFC10
#define REFRESH_MS    (10 * 60 * 1000)   /* everything is sent again this often, in case Home Assistant was down */
#define RETRY_MS      10000              /* after a report that didn't get through */
#define FRAME_MAX     72                 /* fits one Zigbee packet */

static QueueHandle_t write_queue;
static volatile bool joined, just_joined, report_failed;

static void commissioning_cb(uint8_t mode) { esp_zb_bdb_start_top_level_commissioning(mode); }

void esp_zb_app_signal_handler(esp_zb_app_signal_t *sig) {
    esp_zb_app_signal_type_t type = *sig->p_app_signal;
    esp_err_t err = sig->esp_err_status;
    switch (type) {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
        break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err != ESP_OK) {
            esp_zb_scheduler_alarm(commissioning_cb, ESP_ZB_BDB_MODE_INITIALIZATION, 2000);
        } else if (esp_zb_bdb_is_factory_new()) {
            house_log("Zigbee: looking for a network. Press Add device in ZHA");
            esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
        } else {
            house_log("Zigbee: back on the network");
            joined = just_joined = true;
        }
        break;
    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err == ESP_OK) {
            house_log("Zigbee: joined, channel %d", esp_zb_get_current_channel());
            joined = just_joined = true;
        } else if (!joined) {
            esp_zb_scheduler_alarm(commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, 5000);
        }
        break;
    case ESP_ZB_ZDO_SIGNAL_LEAVE: {                  /* removed in ZHA, or "pair" on the console */
        const esp_zb_zdo_signal_leave_params_t *l = esp_zb_app_signal_get_params(sig->p_app_signal);
        if (l && l->leave_type == ESP_ZB_NWK_LEAVE_TYPE_REJOIN) break;   /* the library comes back by itself */
        joined = false;
        house_log("Zigbee: left the network, looking for a new one");
        esp_zb_scheduler_alarm(commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, 2000);
        break; }
    default:
        break;
    }
}

static esp_err_t action_handler(esp_zb_core_action_callback_id_t id, const void *message) {
    if (id == ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID) {
        const esp_zb_zcl_set_attr_value_message_t *m = message;
        if (m->info.cluster == CLUSTER && m->attribute.data.value) {
            /* every writable attribute is one byte */
            zb_write_t w = {m->attribute.id, *(const uint8_t *)m->attribute.data.value};
            xQueueSend(write_queue, &w, 0);
        }
    }
    return ESP_OK;
}

static void confirm_handler(esp_zb_apsde_data_confirm_t confirm) {
    if (confirm.status != 0 && confirm.src_endpoint == ENDPOINT) report_failed = true;
}

static void zb_task(void *arg) {
    static char maker[] = "\x07" "Mailbox", model[] = "\x0E" "House receiver";
    esp_zb_cfg_t cfg = {
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ROUTER,
        .install_code_policy = false,
        .nwk_cfg.zczr_cfg.max_children = 10,
    };
    esp_zb_init(&cfg);

    esp_zb_basic_cluster_cfg_t basic = {.zcl_version = ESP_ZB_ZCL_BASIC_ZCL_VERSION_DEFAULT_VALUE, .power_source = 0x01 /* mains */};
    esp_zb_attribute_list_t *b = esp_zb_basic_cluster_create(&basic);
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(b, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, maker));
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(b, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, model));

    esp_zb_attribute_list_t *c = esp_zb_zcl_attr_list_create(CLUSTER);
    for (int i = 0; i < ATTR_COUNT; i++) {
        uint8_t v[STR_MAX + 1];
        attr_get(i, v);
        if (ATTRS[i].type == T_STR) {                /* the size is fixed here, so start with the longest one */
            memset(v, ' ', sizeof v);
            v[0] = STR_MAX;
        }
        ESP_ERROR_CHECK(esp_zb_custom_cluster_add_custom_attr(c, ATTRS[i].id, ATTRS[i].type,
            ATTRS[i].writable ? ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE : ESP_ZB_ZCL_ATTR_ACCESS_READ_ONLY, v));
    }

    esp_zb_cluster_list_t *cl = esp_zb_zcl_cluster_list_create();
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_basic_cluster(cl, b, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_identify_cluster(cl, esp_zb_identify_cluster_create(NULL), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_custom_cluster(cl, c, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));
    esp_zb_ep_list_t *eps = esp_zb_ep_list_create();
    esp_zb_endpoint_config_t ep = {
        .endpoint = ENDPOINT,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_id = ESP_ZB_HA_RANGE_EXTENDER_DEVICE_ID,
    };
    ESP_ERROR_CHECK(esp_zb_ep_list_add_ep(eps, cl, ep));
    ESP_ERROR_CHECK(esp_zb_device_register(eps));
    esp_zb_core_action_handler_register(action_handler);
    esp_zb_aps_data_confirm_handler_register(confirm_handler);
    ESP_ERROR_CHECK(esp_zb_set_primary_network_channel_set(ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK));
    ESP_ERROR_CHECK(esp_zb_start(false));
    esp_zb_stack_main_loop();
}

void zb_start(QueueHandle_t writes) {
    write_queue = writes;
    esp_zb_platform_config_t cfg = {
        .radio_config = {.radio_mode = ZB_RADIO_MODE_NATIVE},
        .host_config = {.host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE},
    };
    ESP_ERROR_CHECK(esp_zb_platform_config(&cfg));
    xTaskCreate(zb_task, "zigbee", 8192, NULL, 5, NULL);
}

bool zb_joined(void) { return joined; }

void zb_forget_network(void) {
    esp_zb_lock_acquire(portMAX_DELAY);
    esp_zb_bdb_reset_via_local_action();
    esp_zb_lock_release();
}

/* Reports are built here and sent as plain packets, because the library can't report text attributes.
   ZHA reads them like any other attribute report. */
void zb_poll(void) {
    static int64_t next_refresh, not_before;
    static uint8_t frame[FRAME_MAX];
    uint8_t n;
    int64_t now = esp_timer_get_time() / 1000;
    if (!joined || now < not_before) return;
    if (report_failed) {
        report_failed = false;
        not_before = now + RETRY_MS;
        next_refresh = 0;                            /* we don't know which one was lost, so send them all */
        return;
    }
    if (just_joined) { just_joined = false; next_refresh = 0; }
    if (now >= next_refresh) { report_all(); next_refresh = now + REFRESH_MS; }
    if ((n = report_frame(frame, FRAME_MAX)) == 0) return;

    esp_zb_apsde_data_req_t req = {
        .dst_addr_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT,
        .dst_addr.addr_short = 0x0000,
        .dst_endpoint = 1,
        .profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .cluster_id = CLUSTER,
        .src_endpoint = ENDPOINT,
        .asdu_length = n,
        .asdu = frame,
        .tx_options = ESP_ZB_APSDE_TX_OPT_ACK_TX,
        .radius = 0,
    };
    esp_zb_lock_acquire(portMAX_DELAY);
    for (int i = 0; i < ATTR_COUNT; i++) {           /* so that reads from ZHA see the same values */
        uint8_t v[STR_MAX + 1];
        attr_get(i, v);
        esp_zb_zcl_set_attribute_val(ENDPOINT, CLUSTER, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, ATTRS[i].id, v, false);
    }
    if (esp_zb_aps_data_request(&req) != ESP_OK) report_failed = true;
    esp_zb_lock_release();
    not_before = now + 60;                           /* a short gap between packets */
}
