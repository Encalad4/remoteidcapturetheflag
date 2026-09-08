/*
 * =============================================================================
 *  main.cpp - HTIT-Tracker V1.2 Remote ID Simulator (5 UAV)
 * =============================================================================
 *
 *  Placa     : Heltec Wireless Tracker V1.2 (HTIT-Tracker)
 *              ESP32-S3FN8 + SX1262 + UC6580 GNSS + TFT 0.96" 160x80
 *  Protocolo : ASTM F3411-19 / OpenDroneID (BLE4 Legacy Advertising via NimBLE)
 *  Posicao   : Daytona Beach, FL  (29.2108, -81.0228)
 *
 *  AVISO LEGAL:
 *  Este firmware transmite quadros OpenDroneID com identidades FICTICIAS.
 *  Use APENAS em laboratorio RF isolado, para testar receptores / sniffers
 *  (Drone Scanner, OpenDroneID Receiver, DragonSync) ou pesquisa de seguranca.
 *  A responsabilidade pelo uso e do operador.
 * =============================================================================
 */
#include <Arduino.h>

#include "config.h"
#include "drones.h"
#include "rid_ble.h"
#include "display.h"

// ---------- Estado global ----------
static uint32_t tx_count       = 0;
static uint8_t  current_drone  = 0;
static uint8_t  current_msg    = 0;     // 0..3 (RidMsgType)
static uint8_t  msg_counter    = 0;
static uint32_t last_tx_ms     = 0;

// Intervalo entre envios individuais: NUM_DRONES * RID_MSG_COUNT
// envios dentro de TX_INTERVAL_MS (ciclo completo).
static const uint32_t SLOT_MS = TX_INTERVAL_MS / (NUM_DRONES * RID_MSG_COUNT);

// =============================================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("================================================"));
    Serial.println(F(" HTIT-Tracker V1.2 - Remote ID Simulator"));
    Serial.printf ( " Drones   : %d\n", NUM_DRONES);
    Serial.printf ( " Base     : %.4f, %.4f\n", BASE_LAT, BASE_LON);
    Serial.printf ( " Slot     : %lu ms\n", (unsigned long)SLOT_MS);
    Serial.println(F("================================================"));

    display_init();
    rid_ble_init();

    Serial.println(F("[BOOT] Sistema pronto. Iniciando TX..."));
}

// =============================================================================
void loop() {
    const uint32_t now = millis();
    if (now - last_tx_ms < SLOT_MS) return;
    last_tx_ms = now;

    // Transmite a mensagem da vez
    rid_ble_send(current_drone, (RidMsgType)current_msg, msg_counter++);
    tx_count++;

    // Log serial compacto
    Serial.printf("[TX %lu] UAV%d MAC %02X:%02X:%02X:%02X:%02X:%02X msg=%d\n",
        (unsigned long)tx_count, current_drone + 1,
        drones[current_drone].mac[0], drones[current_drone].mac[1],
        drones[current_drone].mac[2], drones[current_drone].mac[3],
        drones[current_drone].mac[4], drones[current_drone].mac[5],
        current_msg);

    // Atualiza display ao final de cada ciclo completo
    if (current_msg == (RID_MSG_COUNT - 1) &&
        current_drone == (NUM_DRONES - 1)) {
        display_update(tx_count, current_drone, current_msg);
    }

    // Avanca estado: tipo de mensagem -> depois proximo drone
    current_msg++;
    if (current_msg >= RID_MSG_COUNT) {
        current_msg = 0;
        current_drone = (current_drone + 1) % NUM_DRONES;
    }
}
