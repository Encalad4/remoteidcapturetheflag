/*
 * =============================================================================
 *  button.cpp - Botao USER (GPIO 0, pull-up, active LOW)
 * =============================================================================
 *  Gera eventos SHORT_PRESS (< 800 ms) e LONG_PRESS (>= 800 ms) apenas
 *  quando o botao eh SOLTO. Assim o clique longo nao gera tambem um short.
 * =============================================================================
 */
#include <Arduino.h>
#include "config.h"
#include "button.h"

static bool     last_stable   = true;     // HIGH = nao pressionado
static uint32_t last_change_ms = 0;
static uint32_t press_start_ms = 0;
static bool     pressed       = false;

void button_init() {
    pinMode(USER_BTN_PIN, INPUT_PULLUP);
    last_stable = digitalRead(USER_BTN_PIN) == HIGH;
    last_change_ms = millis();
}

ButtonEvent button_poll() {
    const bool raw = (digitalRead(USER_BTN_PIN) == HIGH);
    const uint32_t now = millis();

    // Debounce: ignora mudancas rapidas
    if (raw != last_stable) {
        if (now - last_change_ms < BTN_DEBOUNCE_MS) {
            return BTN_NONE;
        }
        last_stable = raw;
        last_change_ms = now;

        if (!raw) {
            // Borda de descida: botao pressionado
            pressed = true;
            press_start_ms = now;
        } else {
            // Borda de subida: botao solto -> decide tipo de clique
            if (pressed) {
                pressed = false;
                uint32_t dur = now - press_start_ms;
                if (dur >= BTN_LONG_PRESS_MS) return BTN_LONG_PRESS;
                else                          return BTN_SHORT_PRESS;
            }
        }
    }
    return BTN_NONE;
}
