/*
 * =============================================================================
 *  rid_ble.cpp - Transmissor OpenDroneID (ASTM F3411) via BLE advertising
 * =============================================================================
 *  Usa Bluedroid (BLEDevice) direto porque precisamos trocar o MAC a cada
 *  advertising (o Drone Scanner agrupa mensagens por MAC em BT4 Legacy).
 *  Com NimBLE-Arduino nao conseguimos trocar o MAC sem headers internos.
 *
 *  Formato BLE (BT4 Legacy Advertising, AD Type 0x16 = Service Data 16-bit):
 *    [len][0x16][0xFA][0xFF][AppCode 0x0D][counter][25 bytes ODID] = 31 bytes
 *
 *  Referencia: opendroneid/transmitter-linux/bluetooth.c
 * =============================================================================
 */
#include <Arduino.h>
#include <math.h>
#include <string.h>

#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_bt_device.h>

#include "config.h"
#include "rid_ble.h"
#include "opendroneid.h"

// Estruturas de encode reutilizadas
static ODID_BasicID_encoded    enc_basic;
static ODID_Location_encoded   enc_location;
static ODID_System_encoded     enc_system;
static ODID_OperatorID_encoded enc_op;

static bool ble_ready = false;

// Parametros de advertising: non-connectable undirected, random address
static esp_ble_adv_params_t adv_params = {
    .adv_int_min        = 0xA0,                    // 100 ms
    .adv_int_max        = 0xA0,
    .adv_type           = ADV_TYPE_NONCONN_IND,
    .own_addr_type      = BLE_ADDR_TYPE_RANDOM,    // usa random address
    .peer_addr          = {0},
    .peer_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy  = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// Callback de GAP - precisa existir mesmo sem fazer nada
static void gapCb(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    // Ignoramos eventos. Apenas para o stack nao reclamar.
    (void)event;
    (void)param;
}

// ---------- helpers ----------

// Aplica um MAC como "Static Random Address" BT4.
// BT4 static random address requer que os 2 bits mais altos sejam 11.
// esp_ble_gap_set_rand_addr espera MSB-first (mesma ordem que escrevemos).
static void applyRandomAddr(const uint8_t* mac) {
    esp_bd_addr_t addr;
    memcpy(addr, mac, 6);
    addr[0] |= 0xC0;   // forca static random
    esp_ble_gap_set_rand_addr(addr);
}

static void encodeAllMessages(FakeDrone& d) {
    // --- BASIC ID ---
    ODID_BasicID_data basic;
    memset(&basic, 0, sizeof(basic));
    basic.UAType = (ODID_uatype_t)d.uas_type;
    basic.IDType = ODID_IDTYPE_SERIAL_NUMBER;
    strncpy(basic.UASID, d.uas_id, sizeof(basic.UASID) - 1);
    encodeBasicIDMessage(&enc_basic, &basic);

    // --- LOCATION / VECTOR (animacao circular, raio ~30 m) ---
    ODID_Location_data loc;
    memset(&loc, 0, sizeof(loc));
    loc.Status          = ODID_STATUS_AIRBORNE;
    loc.Direction       = d.heading_deg;
    loc.SpeedHorizontal = d.speed_ms;
    loc.SpeedVertical   = 0.0f;

    d.anim_phase += 0.05f;
    float dLat = d.lat_offset + (0.00027f * cosf(d.anim_phase));
    float dLon = d.lon_offset + (0.00031f * sinf(d.anim_phase));

    loc.Latitude      = BASE_LAT + dLat;
    loc.Longitude     = BASE_LON + dLon;
    loc.AltitudeBaro  = BASE_ALT_M + d.alt_offset_m;
    loc.AltitudeGeo   = BASE_ALT_M + d.alt_offset_m;
    loc.HeightType    = ODID_HEIGHT_REF_OVER_TAKEOFF;
    loc.Height        = d.alt_offset_m;
    loc.HorizAccuracy = ODID_HOR_ACC_3_METER;
    loc.VertAccuracy  = ODID_VER_ACC_10_METER;
    loc.BaroAccuracy  = ODID_VER_ACC_10_METER;
    loc.SpeedAccuracy = ODID_SPEED_ACC_3_METERS_PER_SECOND;
    loc.TSAccuracy    = ODID_TIME_ACC_1_5_SECOND;
    loc.TimeStamp     = (float)((millis() / 100) % 36000);
    encodeLocationMessage(&enc_location, &loc);

    // --- SYSTEM ---
    ODID_System_data sys;
    memset(&sys, 0, sizeof(sys));
    sys.OperatorLocationType = ODID_OPERATOR_LOCATION_TYPE_TAKEOFF;
    sys.ClassificationType   = ODID_CLASSIFICATION_TYPE_EU;
    sys.OperatorLatitude     = BASE_LAT;
    sys.OperatorLongitude    = BASE_LON;
    sys.AreaCount            = 1;
    sys.AreaRadius           = 0;
    sys.AreaCeiling          = -1000;
    sys.AreaFloor            = -1000;
    sys.CategoryEU           = ODID_CATEGORY_EU_OPEN;
    sys.ClassEU              = ODID_CLASS_EU_CLASS_1;
    sys.OperatorAltitudeGeo  = BASE_ALT_M;
    sys.Timestamp            = (uint32_t)(millis() / 1000);
    encodeSystemMessage(&enc_system, &sys);

    // --- OPERATOR ID ---
    ODID_OperatorID_data op;
    memset(&op, 0, sizeof(op));
    op.OperatorIdType = ODID_OPERATOR_ID;
    strncpy(op.OperatorId, d.op_id, sizeof(op.OperatorId) - 1);
    encodeOperatorIDMessage(&enc_op, &op);
}

// ---------- API publica ----------
void rid_ble_init() {
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    // Libera memoria do Classic BT (ESP32-S3 so tem BLE mesmo, mas nao custa)
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);

    if (esp_bt_controller_init(&bt_cfg) != ESP_OK) {
        Serial.println(F("[BLE] controller_init falhou"));
        return;
    }
    if (esp_bt_controller_enable(ESP_BT_MODE_BLE) != ESP_OK) {
        Serial.println(F("[BLE] controller_enable falhou"));
        return;
    }
    if (esp_bluedroid_init() != ESP_OK) {
        Serial.println(F("[BLE] bluedroid_init falhou"));
        return;
    }
    if (esp_bluedroid_enable() != ESP_OK) {
        Serial.println(F("[BLE] bluedroid_enable falhou"));
        return;
    }
    esp_ble_gap_register_callback(gapCb);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, (esp_power_level_t)BLE_TX_POWER);

    ble_ready = true;
    Serial.println(F("[BLE] Bluedroid pronto (random-addr)."));
}

void rid_ble_send(uint8_t drone_idx, RidMsgType msg_type, uint8_t msg_counter) {
    if (drone_idx >= NUM_DRONES || !ble_ready) return;
    FakeDrone& d = drones[drone_idx];

    // Para advertising atual (se estiver ativo)
    esp_ble_gap_stop_advertising();

    // Aplica o MAC random deste drone
    applyRandomAddr(d.mac);

    // Codifica as mensagens ODID
    encodeAllMessages(d);

    uint8_t* msg25 = nullptr;
    switch (msg_type) {
        case RID_MSG_BASIC:    msg25 = (uint8_t*)&enc_basic;    break;
        case RID_MSG_LOCATION: msg25 = (uint8_t*)&enc_location; break;
        case RID_MSG_SYSTEM:   msg25 = (uint8_t*)&enc_system;   break;
        case RID_MSG_OPERATOR: msg25 = (uint8_t*)&enc_op;       break;
        default: return;
    }

    // Monta AD payload bruto:
    // [len=30][0x16][UUID LSB][UUID MSB][0x0D][counter][25b ODID] = 31 bytes
    uint8_t adv_data[31];
    adv_data[0] = 30;          // length (AD type + 29 bytes data)
    adv_data[1] = 0x16;        // AD Type: Service Data - 16-bit UUID
    adv_data[2] = 0xFA;        // UUID LSB
    adv_data[3] = 0xFF;        // UUID MSB (= 0xFFFA)
    adv_data[4] = 0x0D;        // OpenDroneID Application Code
    adv_data[5] = msg_counter;
    memcpy(&adv_data[6], msg25, 25);

    esp_err_t rc = esp_ble_gap_config_adv_data_raw(adv_data, sizeof(adv_data));
    if (rc != ESP_OK) {
        Serial.printf("[BLE] config_adv_data_raw rc=%d\n", rc);
        return;
    }

    rc = esp_ble_gap_start_advertising(&adv_params);
    if (rc != ESP_OK) {
        Serial.printf("[BLE] start_advertising rc=%d\n", rc);
    }
}
