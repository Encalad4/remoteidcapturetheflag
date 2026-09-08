/*
 * =============================================================================
 *  config.h - Parametros do simulador Remote ID
 * =============================================================================
 *  Pinagem baseada no projeto RID_1 (ja validado com display OK).
 * =============================================================================
 */
#ifndef _SIM_CONFIG_H_
#define _SIM_CONFIG_H_

// --- Numero de drones simulados ---
#define NUM_DRONES          5

// --- Cadencia total (um ciclo completo de todos drones) ---
// Com 5 drones * 4 mensagens = 20 slots. 2000ms / 20 = 100ms por advertising,
// tempo suficiente para scanners BLE Android capturarem cada quadro.
#define TX_INTERVAL_MS      2000

// --- Localizacao base: Daytona Beach, FL ---
//29.187100319998926, -80.98734148104997
#define BASE_LAT            29.1871
#define BASE_LON           -80.9873
#define BASE_ALT_M          10.0

// =============================================================================
//  PINAGEM - selecionada pela board via build_flags:
//    -DBOARD_WIRELESS_TRACKER_V1_2   : Heltec HTIT-Tracker V1.2 (TFT ST7735)
//    -DBOARD_WIFI_LORA_32_V4         : Heltec WiFi LoRa 32 V4   (OLED SSD1306)
// =============================================================================

#if defined(BOARD_WIFI_LORA_32_V4)
    // ===== Heltec WiFi LoRa 32 V4 (HTIT-WB32LAF V4.3) =====
    #define VEXT_CTRL_PIN       36
    #define VEXT_ACTIVE_LEVEL   LOW

    #define OLED_SDA_PIN        17
    #define OLED_SCL_PIN        18
    #define OLED_RST_PIN        21
    #define OLED_I2C_ADDR       0x3C

    #define USER_BTN_PIN        0

#else  // BOARD_WIRELESS_TRACKER_V1_2 (default)
    // --- Alimentacao Vext (liga TFT + GNSS) ---
    // HIGH = Vext ligado  (convencao Heltec V1.2)
    #define VEXT_CTRL_PIN       3
    #define VEXT_ACTIVE_LEVEL   HIGH

    // --- TFT ST7735 0.96" 160x80 (FSPI) ---
    #define TFT_CS_PIN          38
    #define TFT_DC_PIN          40
    #define TFT_RST_PIN         39
    #define TFT_SCLK_PIN        41
    #define TFT_MOSI_PIN        42
    #define TFT_BL_PIN          21      // backlight (HIGH = ligado)

    #define USER_BTN_PIN        0
#endif

// --- Potencia BLE TX ---
// Opcoes: ESP_PWR_LVL_N12 ... ESP_PWR_LVL_P9
// P9 = +9 dBm (maximo). Use valor mais baixo (N0, P3) em bancada.
#define BLE_TX_POWER        ESP_PWR_LVL_P9

#endif // _SIM_CONFIG_H_
