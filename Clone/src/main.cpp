/*
 * =============================================================================
 *  main.cpp - HTIT-Tracker V1.2 Remote ID CLONER
 * =============================================================================
 *
 *  Fluxo:
 *   1) SCANNING     -> lista UAVs detectados via BLE
 *                      SHORT: navega,  LONG: seleciona
 *   2) CONFIRM      -> mostra detalhes, pergunta "Clonar?"
 *                      SHORT: sim,  LONG: cancela -> volta SCANNING
 *   3) READY_TO_TX  -> "Iniciar transmissao?"
 *                      SHORT: sim -> TRANSMITTING,  LONG: cancela
 *   4) TRANSMITTING -> transmite o clone a 2 Hz
 *                      LONG: para -> STOPPED
 *   5) STOPPED      -> SHORT: volta a SCANNING,  LONG: retoma TX
 *
 *  AVISO LEGAL:
 *  Clonar Remote ID de outra aeronave pode violar legislacao federal
 *  (FAA 14 CFR Part 89 / ANAC / EASA). Use APENAS em laboratorio isolado,
 *  com autorizacao, ou em seus proprios equipamentos. Por padrao, o clone
 *  e prefixado com "CLONE-" para distingui-lo do original.
 * =============================================================================
 */
#include <Arduino.h>

#include "config.h"
#include "ble_base.h"
#include "button.h"
#include "display.h"
#include "rid_sniffer.h"
#include "rid_tx.h"

enum State {
    STATE_SCANNING,
    STATE_CONFIRM_CLONE,
    STATE_READY_TO_TX,
    STATE_TRANSMITTING,
    STATE_STOPPED,
};

static State      state         = STATE_SCANNING;
static int        selected_idx  = 0;
static UavRecord  captured;          // snapshot do UAV selecionado
static bool       has_capture   = false;
static uint32_t   last_tx_ms    = 0;
static uint32_t   last_ui_ms    = 0;
static uint32_t   tx_counter    = 0;

// =============================================================================
static void enterScanning() {
    state = STATE_SCANNING;
    selected_idx = 0;
    has_capture = false;
    rid_tx_stop();
    sniffer_clear();
    sniffer_start();
    Serial.println(F("[STATE] SCANNING"));
}

static void enterConfirmClone() {
    state = STATE_CONFIRM_CLONE;
    sniffer_stop();
    Serial.printf("[STATE] CONFIRM_CLONE  UAV:%s  OP:%s\n",
                  captured.has_basic_id ? captured.uas_id : "(sem Basic)",
                  captured.has_operator ? captured.op_id : "(sem Op)");
    display_details(&captured, "Clonar? S:sim L:nao");
}

static void enterReadyToTx() {
    state = STATE_READY_TO_TX;
    Serial.println(F("[STATE] READY_TO_TX"));
    display_details(&captured, "TX? S:iniciar L:nao");
}

static void enterTransmitting() {
    state = STATE_TRANSMITTING;
    tx_counter = 0;
    rid_tx_set_source(&captured);
    rid_tx_start();
    last_tx_ms = 0;
    Serial.println(F("[STATE] TRANSMITTING"));
    display_transmitting(&captured, tx_counter);
}

static void enterStopped() {
    state = STATE_STOPPED;
    rid_tx_stop();
    Serial.println(F("[STATE] STOPPED"));
    display_stopped(&captured);
}

// =============================================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("=================================================="));
    Serial.println(F(" HTIT-Tracker V1.2 - Remote ID CLONER"));
    Serial.println(F(" Uso restrito: laboratorio / auto-clonagem"));
    Serial.println(F("=================================================="));

    display_init();
    display_info("RID CLONER", "Iniciando...");

    button_init();

    if (!ble_base_init()) {
        display_info("ERRO", "BLE init falhou");
        while (1) delay(1000);
    }

    sniffer_init();
    rid_tx_init();

    enterScanning();
}

// =============================================================================
void loop() {
    ButtonEvent ev = button_poll();
    const uint32_t now = millis();

    switch (state) {
        // ---------------------------------------------------------------------
        case STATE_SCANNING: {
            int n = sniffer_visible_count();
            if (selected_idx >= n && n > 0) selected_idx = 0;

            // Atualiza display ~5 Hz
            if (now - last_ui_ms > 200) {
                last_ui_ms = now;
                UavRecord* sel = (n > 0) ? sniffer_get(selected_idx) : nullptr;
                display_scanning(n, selected_idx, sel);
            }

            if (ev == BTN_SHORT_PRESS && n > 0) {
                selected_idx = (selected_idx + 1) % n;
                last_ui_ms = 0;  // forca redraw
            } else if (ev == BTN_LONG_PRESS && n > 0) {
                UavRecord* sel = sniffer_get(selected_idx);
                if (sel) {
                    memcpy(&captured, sel, sizeof(UavRecord));
                    has_capture = true;
                    enterConfirmClone();
                }
            }
            break;
        }

        // ---------------------------------------------------------------------
        case STATE_CONFIRM_CLONE: {
            if (ev == BTN_SHORT_PRESS) {
                enterReadyToTx();
            } else if (ev == BTN_LONG_PRESS) {
                enterScanning();
            }
            break;
        }

        // ---------------------------------------------------------------------
        case STATE_READY_TO_TX: {
            if (ev == BTN_SHORT_PRESS) {
                enterTransmitting();
            } else if (ev == BTN_LONG_PRESS) {
                enterScanning();
            }
            break;
        }

        // ---------------------------------------------------------------------
        case STATE_TRANSMITTING: {
            // Transmite a cada 500 ms (envia 1 mensagem ODID por vez,
            // ciclando BASIC/LOC/SYS/OPID internamente em rid_tx_tick)
            if (now - last_tx_ms >= TX_INTERVAL_MS / 4) {
                last_tx_ms = now;
                rid_tx_tick();
                tx_counter++;

                // Atualiza display a cada ciclo completo (4 mensagens)
                if ((tx_counter % 4) == 0) {
                    display_transmitting(&captured, tx_counter);
                }
            }

            if (ev == BTN_LONG_PRESS) {
                enterStopped();
            }
            break;
        }

        // ---------------------------------------------------------------------
        case STATE_STOPPED: {
            if (ev == BTN_SHORT_PRESS) {
                enterScanning();
            } else if (ev == BTN_LONG_PRESS) {
                enterTransmitting();   // retoma TX
            }
            break;
        }
    }
}
