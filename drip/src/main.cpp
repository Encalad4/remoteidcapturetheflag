/*
 * =============================================================================
 *  main.cpp - HTIT-Tracker V1.2  DRIP-Lite Signer
 * =============================================================================
 *  Transmite 1 UAV legitimo com OpenDroneID + Authentication Message
 *  assinada (HMAC-SHA256). Um viewer Web BLE valida e exibe TRUSTED.
 *
 *  Ciclo de 5 slots x 100 ms = 500 ms:
 *    BASIC -> LOCATION -> SYSTEM -> OPERATOR -> AUTH(do ultimo LOCATION)
 * =============================================================================
 */
#include <Arduino.h>

#include "config.h"
#include "rid_ble.h"
#include "display.h"

static uint32_t tx_ms     = 0;
static uint8_t  cur_slot  = 0;
static uint16_t loc_ctr   = 0;      // contador do Location sendo assinado
static uint32_t cycles    = 0;
static uint32_t auth_txs  = 0;

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("=================================================="));
    Serial.println(F(" DRIP-Lite CS538 (HMAC-SHA256)"));
    Serial.printf ( " UAS_ID : %s\n", LEGIT_UAS_ID);
    Serial.printf ( " OP_ID  : %s\n", LEGIT_OP_ID);
    Serial.println(F("=================================================="));

    display_init();
    rid_ble_init();
}

void loop() {
    const uint32_t now = millis();
    if (now - tx_ms < SLOT_MS) return;
    tx_ms = now;

    RidMsgSlot slot = (RidMsgSlot)cur_slot;

    // Antes de transmitir Location, incrementa o contador
    if (slot == SLOT_LOCATION) loc_ctr++;

    rid_ble_send_slot(slot, loc_ctr);

    if (slot == SLOT_AUTH) auth_txs++;

    Serial.printf("[TX] slot=%d loc_ctr=%u\n", cur_slot, loc_ctr);

    cur_slot++;
    if (cur_slot >= CYCLE_SLOTS) {
        cur_slot = 0;
        cycles++;
        if ((cycles % 2) == 0) display_update(cycles, auth_txs);
    }
}
