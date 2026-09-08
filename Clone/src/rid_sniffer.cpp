/*
 * =============================================================================
 *  rid_sniffer.cpp - Scanner BLE + decoder OpenDroneID (Bluedroid)
 * =============================================================================
 *  Escuta advertisers BLE e filtra pacotes OpenDroneID:
 *   - AD Type 0x16 (Service Data - 16-bit UUID)
 *   - UUID = 0xFFFA
 *   - AppCode = 0x0D
 *
 *  IMPORTANTE: esp_ble_gap_set_scan_params e assincrono. O scan so pode
 *  iniciar depois do evento ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT. Por
 *  isso mantemos a flag 'params_ready' e um flag 'want_scan' para iniciar
 *  o scan assim que os parametros estiverem aplicados.
 * =============================================================================
 */
#include <Arduino.h>
#include <string.h>

#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>

#include "config.h"
#include "rid_sniffer.h"
#include "opendroneid.h"

// ---------- estado ----------
static UavRecord uavs[MAX_DISCOVERED_UAVS];
static bool      scanning      = false;
static bool      params_ready  = false;   // scan params aceitos pelo stack
static bool      want_scan     = false;   // pedido pendente de iniciar scan
static uint32_t  packets_seen  = 0;       // total de pacotes BLE recebidos

static esp_ble_scan_params_t scan_params = {
    .scan_type          = BLE_SCAN_TYPE_ACTIVE,   // active = mais robusto
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval      = 0x50,   // 50 ms
    .scan_window        = 0x30,   // 30 ms ativo por ciclo
    .scan_duplicate     = BLE_SCAN_DUPLICATE_DISABLE,
};

// ---------- helpers ----------
static int findOrAlloc(const uint8_t* mac) {
    int free_slot = -1;
    int oldest_idx = -1;
    uint32_t oldest_age = 0;
    uint32_t now = millis();

    for (int i = 0; i < MAX_DISCOVERED_UAVS; i++) {
        if (uavs[i].used && memcmp(uavs[i].mac, mac, 6) == 0) return i;
        if (!uavs[i].used && free_slot < 0) free_slot = i;
        if (uavs[i].used) {
            uint32_t age = now - uavs[i].last_seen_ms;
            if (age > oldest_age) { oldest_age = age; oldest_idx = i; }
        }
    }
    if (free_slot >= 0) {
        memset(&uavs[free_slot], 0, sizeof(UavRecord));
        uavs[free_slot].used = true;
        memcpy(uavs[free_slot].mac, mac, 6);
        return free_slot;
    }
    if (oldest_idx >= 0) {
        memset(&uavs[oldest_idx], 0, sizeof(UavRecord));
        uavs[oldest_idx].used = true;
        memcpy(uavs[oldest_idx].mac, mac, 6);
        return oldest_idx;
    }
    return -1;
}

static void processOdidMsg(UavRecord& u, const uint8_t* msg25) {
    uint8_t msg_type = (msg25[0] & 0xF0) >> 4;

    switch (msg_type) {
        case ODID_MESSAGETYPE_BASIC_ID: {
            ODID_BasicID_data b;
            if (decodeBasicIDMessage(&b,
                    (ODID_BasicID_encoded*)msg25) == ODID_SUCCESS) {
                strncpy(u.uas_id, b.UASID, UAS_ID_LEN);
                u.uas_id[UAS_ID_LEN] = 0;
                u.ua_type = (uint8_t)b.UAType;
                u.has_basic_id = true;
            }
            break;
        }
        case ODID_MESSAGETYPE_LOCATION: {
            ODID_Location_data loc;
            if (decodeLocationMessage(&loc,
                    (ODID_Location_encoded*)msg25) == ODID_SUCCESS) {
                u.lat         = loc.Latitude;
                u.lon         = loc.Longitude;
                u.alt_geo_m   = loc.AltitudeGeo;
                u.speed_ms    = loc.SpeedHorizontal;
                u.heading_deg = loc.Direction;
                u.has_location = true;
            }
            break;
        }
        case ODID_MESSAGETYPE_OPERATOR_ID: {
            ODID_OperatorID_data op;
            if (decodeOperatorIDMessage(&op,
                    (ODID_OperatorID_encoded*)msg25) == ODID_SUCCESS) {
                strncpy(u.op_id, op.OperatorId, OP_ID_LEN);
                u.op_id[OP_ID_LEN] = 0;
                u.has_operator = true;
            }
            break;
        }
        default:
            break;
    }
}

static bool parseAdvData(const uint8_t* data, uint8_t len,
                         const uint8_t* mac, int8_t rssi) {
    uint8_t i = 0;
    bool odid_found = false;
    while (i < len) {
        uint8_t field_len = data[i];
        if (field_len == 0) break;
        if (i + 1 + field_len > len) break;
        uint8_t field_type = data[i + 1];

        if (field_type == 0x16 && field_len >= 4) {
            uint16_t uuid = data[i + 2] | (data[i + 3] << 8);
            if (uuid == 0xFFFA) {
                // payload esperado: [AppCode 0x0D][counter][25 byte ODID]
                // field_len = 1 (type) + 2 (UUID) + payload
                // entao payload_len = field_len - 3
                int payload_len = field_len - 3;
                if (payload_len >= 27 && data[i + 4] == 0x0D) {
                    const uint8_t* odid_msg = &data[i + 6];

                    int slot = findOrAlloc(mac);
                    if (slot >= 0) {
                        UavRecord& u = uavs[slot];
                        u.rssi = rssi;
                        u.last_seen_ms = millis();
                        u.msg_count++;
                        processOdidMsg(u, odid_msg);
                        odid_found = true;
                    }
                }
            }
        }
        i += field_len + 1;
    }
    return odid_found;
}

// ---------- callback GAP ----------
static void gapCb(esp_gap_ble_cb_event_t event,
                  esp_ble_gap_cb_param_t *param) {
    switch (event) {
        case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT: {
            if (param->scan_param_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                params_ready = true;
                Serial.println(F("[SNIFF] scan params OK"));
                // Se o usuario ja pediu para iniciar, inicia agora
                if (want_scan && !scanning) {
                    want_scan = false;
                    esp_err_t rc = esp_ble_gap_start_scanning(0);
                    Serial.printf("[SNIFF] start_scanning rc=%d\n", rc);
                }
            } else {
                Serial.printf("[SNIFF] scan_params FALHA status=%d\n",
                              param->scan_param_cmpl.status);
            }
            break;
        }

        case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT: {
            if (param->scan_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                scanning = true;
                Serial.println(F("[SNIFF] scan iniciado OK"));
            } else {
                Serial.printf("[SNIFF] start FALHOU status=%d\n",
                              param->scan_start_cmpl.status);
            }
            break;
        }

        case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT: {
            scanning = false;
            Serial.println(F("[SNIFF] scan parado"));
            break;
        }

        case ESP_GAP_BLE_SCAN_RESULT_EVT: {
            auto& p = param->scan_rst;
            if (p.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT) {
                packets_seen++;
                bool hit = parseAdvData(p.ble_adv,
                                        p.adv_data_len + p.scan_rsp_len,
                                        p.bda, p.rssi);
                // Log a cada 50 pacotes para ver se esta chegando
                if ((packets_seen % 50) == 0) {
                    Serial.printf("[SNIFF] pacotes_totais=%lu uavs_odid=%d\n",
                                  (unsigned long)packets_seen,
                                  sniffer_visible_count());
                }
                // Primeira vez que acha ODID num MAC novo, loga
                (void)hit;
            }
            break;
        }

        default:
            break;
    }
}

// ---------- API publica ----------
void sniffer_handle_gap_event(esp_gap_ble_cb_event_t event,
                              esp_ble_gap_cb_param_t *param) {
    gapCb(event, param);
}

void sniffer_init() {
    memset(uavs, 0, sizeof(uavs));
    params_ready = false;
    packets_seen = 0;
    esp_err_t rc = esp_ble_gap_set_scan_params(&scan_params);
    Serial.printf("[SNIFF] set_scan_params rc=%d (aguardando ack)\n", rc);
    // O resultado real chega via ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT
}

void sniffer_start() {
    if (scanning) return;
    if (!params_ready) {
        // params ainda nao confirmados pelo stack - pendura pedido
        want_scan = true;
        Serial.println(F("[SNIFF] scan pedido (aguarda params)"));
        return;
    }
    esp_err_t rc = esp_ble_gap_start_scanning(0);
    Serial.printf("[SNIFF] start_scanning rc=%d\n", rc);
}

void sniffer_stop() {
    if (!scanning) { want_scan = false; return; }
    esp_ble_gap_stop_scanning();
}

void sniffer_clear() {
    memset(uavs, 0, sizeof(uavs));
}

int sniffer_visible_count() {
    uint32_t now = millis();
    int n = 0;
    for (int i = 0; i < MAX_DISCOVERED_UAVS; i++) {
        if (uavs[i].used && (now - uavs[i].last_seen_ms) <= SCAN_VISIBLE_MS) n++;
    }
    return n;
}

UavRecord* sniffer_get(int visible_index) {
    uint32_t now = millis();
    int n = 0;
    for (int i = 0; i < MAX_DISCOVERED_UAVS; i++) {
        if (uavs[i].used && (now - uavs[i].last_seen_ms) <= SCAN_VISIBLE_MS) {
            if (n == visible_index) return &uavs[i];
            n++;
        }
    }
    return nullptr;
}
