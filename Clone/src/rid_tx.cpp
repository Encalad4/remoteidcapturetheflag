/*
 * =============================================================================
 *  rid_tx.cpp - Transmissor OpenDroneID do clone (Bluedroid)
 * =============================================================================
 *  Clona o UAV capturado e re-transmite com:
 *   - MAC = MAC original do alvo (definido como random address BT4)
 *   - UAS_ID = "CLONE-" + uas_id original (evita confusao bit-a-bit)
 *   - Operator ID = original
 *   - Location = original (animada se possivel) ou posicao base
 * =============================================================================
 */
#include <Arduino.h>
#include <math.h>
#include <string.h>

#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>

#include "config.h"
#include "rid_tx.h"
#include "opendroneid.h"

// ---------- estado ----------
static UavRecord clone_src;
static bool      has_source = false;
static bool      tx_active = false;
static uint8_t   msg_counter = 0;
static uint8_t   current_msg_type = 0;   // 0..3
static float     anim_phase = 0.0f;

static ODID_BasicID_encoded    enc_basic;
static ODID_Location_encoded   enc_location;
static ODID_System_encoded     enc_system;
static ODID_OperatorID_encoded enc_op;
static uint8_t                 enc_fake_auth[25];
static uint16_t                fake_loc_counter = 0;

static esp_ble_adv_params_t adv_params = {
    .adv_int_min        = 0xA0,                 // 100 ms
    .adv_int_max        = 0xA0,
    .adv_type           = ADV_TYPE_NONCONN_IND,
    .own_addr_type      = BLE_ADDR_TYPE_RANDOM,
    .peer_addr          = {0},
    .peer_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy  = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// ---------- helpers ----------
static void applyRandomAddr(const uint8_t* mac) {
    esp_bd_addr_t addr;
    memcpy(addr, mac, 6);
    addr[0] |= 0xC0;
    esp_ble_gap_set_rand_addr(addr);
}

static void buildUasId(char* out, size_t out_size, const char* original) {
    // Adiciona CLONE_PREFIX para distinguir do original.
    // Formato ANSI/CTA-2063-A permite max 20 chars.
    const char* prefix = CLONE_PREFIX;
    size_t plen = strlen(prefix);
    if (plen >= out_size) plen = out_size - 1;
    memcpy(out, prefix, plen);
    // Preenche com parte do original ate 20 chars
    size_t remaining = out_size - 1 - plen;
    strncpy(&out[plen], original, remaining);
    out[out_size - 1] = 0;
}

static void encodeAllFromClone() {
    // --- BASIC ID ---
    ODID_BasicID_data basic;
    memset(&basic, 0, sizeof(basic));
    basic.UAType = (ODID_uatype_t)clone_src.ua_type;
    basic.IDType = ODID_IDTYPE_SERIAL_NUMBER;
    char cloned_id[UAS_ID_LEN + 1];
    buildUasId(cloned_id, sizeof(cloned_id),
               clone_src.has_basic_id ? clone_src.uas_id : "UNKNOWN");
    strncpy(basic.UASID, cloned_id, sizeof(basic.UASID) - 1);
    encodeBasicIDMessage(&enc_basic, &basic);

    // --- LOCATION ---
    ODID_Location_data loc;
    memset(&loc, 0, sizeof(loc));
    loc.Status          = ODID_STATUS_AIRBORNE;

    // Se capturamos localizacao, re-usa; senao, base + animacao
    double lat, lon;
    float  alt_m, speed_ms, hdg_deg;
    if (clone_src.has_location) {
        anim_phase += 0.05f;
        lat = clone_src.lat + 0.0001 * cos(anim_phase);   // pequena variacao
        lon = clone_src.lon + 0.0001 * sin(anim_phase);
        alt_m    = clone_src.alt_geo_m;
        speed_ms = clone_src.speed_ms;
        hdg_deg  = clone_src.heading_deg;
    } else {
        anim_phase += 0.05f;
        lat = BASE_LAT + 0.00027f * cos(anim_phase);
        lon = BASE_LON + 0.00031f * sin(anim_phase);
        alt_m    = BASE_ALT_M + 50.0f;
        speed_ms = 5.0f;
        hdg_deg  = anim_phase * 57.29578f;  // rad2deg
    }

    loc.Direction       = hdg_deg;
    loc.SpeedHorizontal = speed_ms;
    loc.SpeedVertical   = 0.0f;
    loc.Latitude        = lat;
    loc.Longitude       = lon;
    loc.AltitudeBaro    = alt_m;
    loc.AltitudeGeo     = alt_m;
    loc.HeightType      = ODID_HEIGHT_REF_OVER_TAKEOFF;
    loc.Height          = alt_m - (float)BASE_ALT_M;
    loc.HorizAccuracy   = ODID_HOR_ACC_3_METER;
    loc.VertAccuracy    = ODID_VER_ACC_10_METER;
    loc.BaroAccuracy    = ODID_VER_ACC_10_METER;
    loc.SpeedAccuracy   = ODID_SPEED_ACC_3_METERS_PER_SECOND;
    loc.TSAccuracy      = ODID_TIME_ACC_1_5_SECOND;
    loc.TimeStamp       = (float)((millis() / 100) % 36000);
    encodeLocationMessage(&enc_location, &loc);

    // --- SYSTEM ---
    ODID_System_data sys;
    memset(&sys, 0, sizeof(sys));
    sys.OperatorLocationType = ODID_OPERATOR_LOCATION_TYPE_TAKEOFF;
    sys.ClassificationType   = ODID_CLASSIFICATION_TYPE_EU;
    sys.OperatorLatitude     = lat;
    sys.OperatorLongitude    = lon;
    sys.AreaCount            = 1;
    sys.AreaRadius           = 0;
    sys.AreaCeiling          = -1000;
    sys.AreaFloor            = -1000;
    sys.CategoryEU           = ODID_CATEGORY_EU_OPEN;
    sys.ClassEU              = ODID_CLASS_EU_CLASS_1;
    sys.OperatorAltitudeGeo  = alt_m;
    sys.Timestamp            = (uint32_t)(millis() / 1000);
    encodeSystemMessage(&enc_system, &sys);

    // --- OPERATOR ID ---
    ODID_OperatorID_data op;
    memset(&op, 0, sizeof(op));
    op.OperatorIdType = ODID_OPERATOR_ID;
    strncpy(op.OperatorId,
            clone_src.has_operator ? clone_src.op_id : "UNKNOWN",
            sizeof(op.OperatorId) - 1);
    encodeOperatorIDMessage(&enc_op, &op);
}

// ---------- API publica ----------
void rid_tx_init() {
    // O Bluedroid e inicializado no main (compartilhado com o sniffer).
    // Aqui apenas configuramos potencia.
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV,
                         (esp_power_level_t)BLE_TX_POWER);
}

void rid_tx_set_source(const UavRecord* src) {
    if (!src) { has_source = false; return; }
    memcpy(&clone_src, src, sizeof(UavRecord));
    has_source = true;
    anim_phase = 0;
    msg_counter = 0;
    current_msg_type = 0;
}

void rid_tx_start() {
    if (!has_source || tx_active) return;
    tx_active = true;
    // Aplica MAC do clone como random address
    applyRandomAddr(clone_src.mac);
    // Primeiro TX sera feito em rid_tx_tick()
}

void rid_tx_stop() {
    if (!tx_active) return;
    esp_ble_gap_stop_advertising();
    tx_active = false;
}

bool rid_tx_is_active() { return tx_active; }

#if CLONE_INCLUDE_FAKE_AUTH
// Constroi uma Authentication Message "valida no formato" mas com HMAC
// forjado (bytes aleatorios). O viewer DRIP vai validar o HMAC, reproduzir
// com a chave legitima, ver que nao bate, e marcar o clone como FORGED.
//
// Layout (igual ao signer legitimo):
//   byte 0    : 0x22  (MsgType=2, ProtoVer=2)
//   byte 1    : 0x0A  (AuthType DRIP-Lite HMAC)
//   bytes 2-5 : timestamp u32 LE (usa millis/1000 + offset)
//   bytes 6-7 : counter u16 LE (incrementa junto com Location)
//   bytes 8-24: 17 bytes aleatorios (clone NAO tem a chave HMAC)
static void buildFakeAuth() {
    memset(enc_fake_auth, 0, 25);
    enc_fake_auth[0] = 0x22;
    enc_fake_auth[1] = 0x0A;

    // Timestamp: tambem offset 2019-01-01 igual ao signer, para nao
    // ser pego pelo filtro de frescor. Usa a mesma base aproximada.
    const uint32_t kEpochBootApprox = 1744848000UL;
    uint32_t unix_secs = kEpochBootApprox + (millis() / 1000);
    uint32_t drip_ts   = unix_secs - 1546300800UL;  // DRIP_EPOCH_OFFSET

    enc_fake_auth[2] = (uint8_t)(drip_ts & 0xFF);
    enc_fake_auth[3] = (uint8_t)((drip_ts >> 8) & 0xFF);
    enc_fake_auth[4] = (uint8_t)((drip_ts >> 16) & 0xFF);
    enc_fake_auth[5] = (uint8_t)((drip_ts >> 24) & 0xFF);

    enc_fake_auth[6] = (uint8_t)(fake_loc_counter & 0xFF);
    enc_fake_auth[7] = (uint8_t)((fake_loc_counter >> 8) & 0xFF);

    // HMAC forjado: 17 bytes aleatorios (clone nao tem a chave)
    for (int i = 8; i < 25; i++) {
        enc_fake_auth[i] = (uint8_t)(esp_random() & 0xFF);
    }
}
#endif

void rid_tx_tick() {
    if (!tx_active || !has_source) return;

    esp_ble_gap_stop_advertising();
    applyRandomAddr(clone_src.mac);

    encodeAllFromClone();

    uint8_t* msg25 = nullptr;

#if CLONE_INCLUDE_FAKE_AUTH
    // Ciclo de 5 slots: BASIC, LOC, SYS, OP, AUTH(fake)
    switch (current_msg_type) {
        case 0: msg25 = (uint8_t*)&enc_basic;    break;
        case 1: msg25 = (uint8_t*)&enc_location;
                fake_loc_counter++;              break;
        case 2: msg25 = (uint8_t*)&enc_system;   break;
        case 3: msg25 = (uint8_t*)&enc_op;       break;
        case 4: buildFakeAuth();
                msg25 = enc_fake_auth;           break;
    }
    const uint8_t kCycle = 5;
#else
    // Ciclo de 4 slots: BASIC, LOC, SYS, OP
    switch (current_msg_type) {
        case 0: msg25 = (uint8_t*)&enc_basic;    break;
        case 1: msg25 = (uint8_t*)&enc_location; break;
        case 2: msg25 = (uint8_t*)&enc_system;   break;
        case 3: msg25 = (uint8_t*)&enc_op;       break;
    }
    const uint8_t kCycle = 4;
#endif

    uint8_t adv_data[31];
    adv_data[0] = 30;
    adv_data[1] = 0x16;
    adv_data[2] = 0xFA;
    adv_data[3] = 0xFF;
    adv_data[4] = 0x0D;
    adv_data[5] = msg_counter++;
    memcpy(&adv_data[6], msg25, 25);

    esp_ble_gap_config_adv_data_raw(adv_data, sizeof(adv_data));
    esp_ble_gap_start_advertising(&adv_params);

    current_msg_type = (current_msg_type + 1) % kCycle;
}
