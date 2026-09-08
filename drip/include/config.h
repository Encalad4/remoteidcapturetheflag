/*
 * =============================================================================
 *  config.h - RID Signer (DRIP-Lite HMAC-SHA256)
 * =============================================================================
 *  Transmite 1 UAV legitimo com Authentication Message adicional, assinada
 *  com HMAC-SHA256 sobre [timestamp|counter|Location msg]. Chave simetrica
 *  pre-compartilhada com o verificador web.
 * =============================================================================
 */
#ifndef _SIM_CONFIG_H_
#define _SIM_CONFIG_H_

// --- Cadencia ---
// 5 slots por ciclo (BASIC/LOC/SYS/OPID/AUTH) × 100 ms = 500 ms ciclo total.
#define SLOT_MS                 100
#define CYCLE_SLOTS             5

// --- Localizacao base: Daytona Beach, FL ---
#define BASE_LAT                29.1870
#define BASE_LON               -80.9875
#define BASE_ALT_M              10.0

// --- Identidade do UAV legitimo ---
#define LEGIT_UAS_ID            "DRIP-DEMO-CS538"
#define LEGIT_OP_ID             "DRIP-CS538-OPERATOR"

// MAC BLE deste UAV (aplicado como static random address)
#define LEGIT_MAC_0             0x02
#define LEGIT_MAC_1             0xAA
#define LEGIT_MAC_2             0xBB
#define LEGIT_MAC_3             0xCC
#define LEGIT_MAC_4             0xDD
#define LEGIT_MAC_5             0x01

// =============================================================================
//  CHAVE HMAC COMPARTILHADA (32 bytes)
// =============================================================================
//  IMPORTANTE: didatica apenas.
//  Em producao, use Ed25519 (chave privada NO drone, publica na web) com
//  distribuicao via DNS (DRIP real, RFC 9374). HMAC simetrica significa que
//  qualquer um que tenha a chave pode forjar -> NAO resolve o problema entre
//  operadores, so entre um operador e o observador.
//  Para esta demo, a chave e compartilhada com o web viewer.
// =============================================================================
#define HMAC_KEY_BYTES { \
    0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0xBA, 0xBE, \
    0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, \
    0xFE, 0xED, 0xFA, 0xCE, 0xDE, 0xAD, 0xC0, 0xDE, \
    0xB0, 0x0B, 0x1E, 0x5F, 0xA1, 0xB2, 0xC3, 0xD4  \
}
#define HMAC_KEY_LEN            32

// =============================================================================
//  PINAGEM - selecionada pela board via build_flags:
//    -DBOARD_WIRELESS_TRACKER_V1_2   : Heltec HTIT-Tracker V1.2 (TFT ST7735)
//    -DBOARD_WIFI_LORA_32_V4         : Heltec WiFi LoRa 32 V4   (OLED SSD1306)
// =============================================================================

#if defined(BOARD_WIFI_LORA_32_V4)
    // ===== Heltec WiFi LoRa 32 V4 (HTIT-WB32LAF V4.3) =====
    // Vext: LOW = LIGADO (invertido em relacao a V1.2!)
    #define VEXT_CTRL_PIN           36
    #define VEXT_ACTIVE_LEVEL       LOW

    // OLED SSD1306 128x64 via I2C
    #define OLED_SDA_PIN            17
    #define OLED_SCL_PIN            18
    #define OLED_RST_PIN            21
    #define OLED_I2C_ADDR           0x3C

    // Botao USER
    #define USER_BTN_PIN            0

#elif defined(BOARD_WIRELESS_TRACKER_V1_2) || !defined(BOARD_WIFI_LORA_32_V4)
    // ===== Heltec Wireless Tracker V1.2 (HTIT-Tracker, default) =====
    // Vext: HIGH = LIGADO
    #define VEXT_CTRL_PIN           3
    #define VEXT_ACTIVE_LEVEL       HIGH

    // TFT ST7735 160x80 via SPI
    #define TFT_CS_PIN              38
    #define TFT_DC_PIN              40
    #define TFT_RST_PIN             39
    #define TFT_SCLK_PIN            41
    #define TFT_MOSI_PIN            42
    #define TFT_BL_PIN              21

    // Botao USER
    #define USER_BTN_PIN            0
#endif

#define BLE_TX_POWER            ESP_PWR_LVL_P9

#endif
