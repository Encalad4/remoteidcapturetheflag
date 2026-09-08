/*
 * =============================================================================
 *  config.h - Parametros do clonador de Remote ID
 * =============================================================================
 */
#ifndef _SIM_CONFIG_H_
#define _SIM_CONFIG_H_

// --- Comportamento ---
#define TX_INTERVAL_MS          500      // 500 ms entre TX no modo transmissor
#define SCAN_VISIBLE_MS         5000     // UAV e "visivel" se visto ha <5s
#define MAX_DISCOVERED_UAVS     16       // capacidade da lista de UAVs

// --- Flag de seguranca: prefixo adicionado ao UAS_ID clonado ---
// Evita que o clone fique identico ao real - fica reconhecivel como teste.
// Se quiser clone bit-a-bit, defina CLONE_PREFIX "" (VOCE ASSUME O RISCO).
#define CLONE_PREFIX            "CS538-"

// --- DRIP-Lite: clone tenta forjar Authentication Message ---
// Se true, o clonador ALEM dos 4 quadros normais tambem transmite uma
// Auth Message com HMAC de bytes aleatorios (nao tem a chave legitima).
// O viewer DRIP detectara como FORGED. Use esse modo para a demo em
// sala mostrar que a autenticacao cripto BLOQUEIA o ataque de clone.
#define CLONE_INCLUDE_FAKE_AUTH true

// Cadencia do clonador: BASIC/LOC/SYS/OPID + AUTH(fake) = 5 slots x 100 ms
#define CLONE_SLOT_MS           100

// --- Localizacao default (usada se o clone nao tem Location capturada) ---
#define BASE_LAT                29.1870    // Daytona Beach, FL
#define BASE_LON               -80.9875
#define BASE_ALT_M              10.0

// =============================================================================
//  PINAGEM - selecionada pela board via build_flags:
//    -DBOARD_WIRELESS_TRACKER_V1_2   : Heltec HTIT-Tracker V1.2 (TFT ST7735)
//    -DBOARD_WIFI_LORA_32_V4         : Heltec WiFi LoRa 32 V4   (OLED SSD1306)
// =============================================================================

#if defined(BOARD_WIFI_LORA_32_V4)
    // ===== Heltec WiFi LoRa 32 V4 (HTIT-WB32LAF V4.3) =====
    #define VEXT_CTRL_PIN           36
    #define VEXT_ACTIVE_LEVEL       LOW

    #define OLED_SDA_PIN            17
    #define OLED_SCL_PIN            18
    #define OLED_RST_PIN            21
    #define OLED_I2C_ADDR           0x3C

    #define USER_BTN_PIN            0

#else  // BOARD_WIRELESS_TRACKER_V1_2 (default)
    #define VEXT_CTRL_PIN           3
    #define VEXT_ACTIVE_LEVEL       HIGH

    // TFT ST7735 0.96" 160x80 (FSPI)
    #define TFT_CS_PIN              38
    #define TFT_DC_PIN              40
    #define TFT_RST_PIN             39
    #define TFT_SCLK_PIN            41
    #define TFT_MOSI_PIN            42
    #define TFT_BL_PIN              21

    // Botao USER (pull-up interno, ativo em LOW)
    #define USER_BTN_PIN            0
#endif

// Potencia BLE
#define BLE_TX_POWER            ESP_PWR_LVL_P9

// Botao
#define BTN_DEBOUNCE_MS         30
#define BTN_LONG_PRESS_MS       800      // > 800 ms = clique longo

#endif
