/*
 * =============================================================================
 *  ble_base.cpp - Inicializacao do controller BT + Bluedroid
 * =============================================================================
 *  Compartilhado pelo sniffer e pelo tx. Chamado 1 vez no boot.
 * =============================================================================
 */
#include <Arduino.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include "ble_base.h"
#include "rid_sniffer.h"

static bool ble_initialized = false;

// Callback GAP centralizado. Encaminha todos os eventos para o sniffer
// (o tx nao precisa de callback porque usa apenas config_adv_data_raw
// + start_advertising).
static void gapCb(esp_gap_ble_cb_event_t event,
                  esp_ble_gap_cb_param_t *param) {
    sniffer_handle_gap_event(event, param);
}

bool ble_base_init() {
    if (ble_initialized) return true;

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);

    if (esp_bt_controller_init(&bt_cfg) != ESP_OK) {
        Serial.println(F("[BLE] controller_init falhou"));
        return false;
    }
    if (esp_bt_controller_enable(ESP_BT_MODE_BLE) != ESP_OK) {
        Serial.println(F("[BLE] controller_enable falhou"));
        return false;
    }
    if (esp_bluedroid_init() != ESP_OK) {
        Serial.println(F("[BLE] bluedroid_init falhou"));
        return false;
    }
    if (esp_bluedroid_enable() != ESP_OK) {
        Serial.println(F("[BLE] bluedroid_enable falhou"));
        return false;
    }
    esp_ble_gap_register_callback(gapCb);

    ble_initialized = true;
    Serial.println(F("[BLE] Bluedroid pronto."));
    return true;
}
