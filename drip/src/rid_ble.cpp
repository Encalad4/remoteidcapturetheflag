/*
 * =============================================================================
 *  rid_ble.cpp - Transmissor OpenDroneID + DRIP-Lite Authentication
 * =============================================================================
 *  A cada ciclo de 5 slots transmite em BLE:
 *    1) Basic ID      (MsgType 0x0)
 *    2) Location      (MsgType 0x1) - conteudo que sera assinado
 *    3) System        (MsgType 0x4)
 *    4) Operator ID   (MsgType 0x5)
 *    5) Authentication (MsgType 0x2, AuthType=0x0A) - HMAC sobre Location
 *
 *  A Auth Message carrega o HMAC da Location IMEDIATAMENTE anterior, com
 *  timestamp fresco. Assim o receptor pode validar se esse UAV tem a chave
 *  correta (= eh o legitimo) e se o quadro nao foi replayado.
 * =============================================================================
 */
#include <Arduino.h>
#include <math.h>
#include <string.h>

#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>

#include "config.h"
#include "rid_ble.h"
#include "opendroneid.h"
#include "drip_auth.h"

// ---------- estado ----------
static ODID_BasicID_encoded    enc_basic;
static ODID_Location_encoded   enc_location;
static ODID_System_encoded     enc_system;
static ODID_OperatorID_encoded enc_op;
static uint8_t                 enc_auth[25];
static uint8_t                 msg_counter = 0;

static float anim_phase = 0.0f;

static esp_ble_adv_params_t adv_params = {
    .adv_int_min        = 0xA0,
    .adv_int_max        = 0xA0,
    .adv_type           = ADV_TYPE_NONCONN_IND,
    .own_addr_type      = BLE_ADDR_TYPE_RANDOM,
    .peer_addr          = {0},
    .peer_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy  = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void gapCb(esp_gap_ble_cb_event_t event,
                  esp_ble_gap_cb_param_t *param) {
    (void)event; (void)param;
}

// ---------- helpers ----------
static void applyRandomAddr() {
    esp_bd_addr_t addr = {
        LEGIT_MAC_0, LEGIT_MAC_1, LEGIT_MAC_2,
        LEGIT_MAC_3, LEGIT_MAC_4, LEGIT_MAC_5
    };
    addr[0] |= 0xC0;   // static random
    esp_ble_gap_set_rand_addr(addr);
}

static void encodeStandardMessages() {
    // --- BASIC ID ---
    ODID_BasicID_data basic;
    memset(&basic, 0, sizeof(basic));
    basic.UAType = ODID_UATYPE_HELICOPTER_OR_MULTIROTOR;
    basic.IDType = ODID_IDTYPE_SERIAL_NUMBER;
    strncpy(basic.UASID, LEGIT_UAS_ID, sizeof(basic.UASID) - 1);
    encodeBasicIDMessage(&enc_basic, &basic);

    // --- LOCATION (animacao circular) ---
    ODID_Location_data loc;
    memset(&loc, 0, sizeof(loc));
    loc.Status          = ODID_STATUS_AIRBORNE;

    anim_phase += 0.05f;
    float dLat = 0.00027f * cosf(anim_phase);
    float dLon = 0.00031f * sinf(anim_phase);
    loc.Latitude      = BASE_LAT + dLat;
    loc.Longitude     = BASE_LON + dLon;
    loc.AltitudeBaro  = BASE_ALT_M + 50.0f;
    loc.AltitudeGeo   = BASE_ALT_M + 50.0f;
    loc.Direction       = fmodf(anim_phase * 57.29578f, 360.0f);
    loc.SpeedHorizontal = 5.0f;
    loc.SpeedVertical   = 0.0f;
    loc.HeightType    = ODID_HEIGHT_REF_OVER_TAKEOFF;
    loc.Height        = 50.0f;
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
    strncpy(op.OperatorId, LEGIT_OP_ID, sizeof(op.OperatorId) - 1);
    encodeOperatorIDMessage(&enc_op, &op);
}

static void sendRawAdv(const uint8_t* msg25, uint8_t counter) {
    uint8_t adv_data[31];
    adv_data[0] = 30;
    adv_data[1] = 0x16;
    adv_data[2] = 0xFA;
    adv_data[3] = 0xFF;
    adv_data[4] = 0x0D;   // OpenDroneID AppCode
    adv_data[5] = counter;
    memcpy(&adv_data[6], msg25, 25);

    esp_ble_gap_stop_advertising();
    applyRandomAddr();
    esp_ble_gap_config_adv_data_raw(adv_data, sizeof(adv_data));
    esp_ble_gap_start_advertising(&adv_params);
}

// ---------- API publica ----------
void rid_ble_init() {
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_init(&bt_cfg);
    esp_bt_controller_enable(ESP_BT_MODE_BLE);
    esp_bluedroid_init();
    esp_bluedroid_enable();
    esp_ble_gap_register_callback(gapCb);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, (esp_power_level_t)BLE_TX_POWER);

    // Pre-encoda tudo uma vez para o 1o ciclo
    encodeStandardMessages();
    Serial.println(F("[BLE] Signer Bluedroid pronto."));
}

void rid_ble_send_slot(RidMsgSlot slot, uint16_t loc_counter) {
    uint8_t* payload = nullptr;

    // Re-encoda a cada BASIC (1/ciclo) para atualizar Location animada
    if (slot == SLOT_BASIC) encodeStandardMessages();

    switch (slot) {
        case SLOT_BASIC:    payload = (uint8_t*)&enc_basic;    break;
        case SLOT_LOCATION: payload = (uint8_t*)&enc_location; break;
        case SLOT_SYSTEM:   payload = (uint8_t*)&enc_system;   break;
        case SLOT_OPERATOR: payload = (uint8_t*)&enc_op;       break;

        case SLOT_AUTH: {
            // Assina a Location que acabou de ser transmitida
            uint32_t ts = drip_epoch_now();
            drip_auth_build(enc_auth,
                            (uint8_t*)&enc_location,
                            loc_counter,
                            ts);
            payload = enc_auth;
            break;
        }

        default: return;
    }

    sendRawAdv(payload, msg_counter++);
}
