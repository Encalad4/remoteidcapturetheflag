/*
 * =============================================================================
 *  display.cpp - DRIP Signer UI
 *  Dual-board: TFT ST7735 (V1.2) ou OLED SSD1306 (V4)
 * =============================================================================
 */
#include <Arduino.h>
#include "config.h"
#include "display.h"

// =============================================================================
//  ===== TFT (Heltec Wireless Tracker V1.2) =====
// =============================================================================
#if !defined(BOARD_WIFI_LORA_32_V4)

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

static SPIClass spiLCD(FSPI);
static Adafruit_ST7735 tft(&spiLCD, TFT_CS_PIN, TFT_DC_PIN, TFT_RST_PIN);

#define COL_BG       ST77XX_BLACK
#define COL_TITLE    ST77XX_GREEN
#define COL_TEXT     ST77XX_WHITE
#define COL_HILITE   ST77XX_YELLOW
#define COL_INFO     ST77XX_CYAN
#define COL_FOOTER   ST77XX_MAGENTA
#define COL_LINE     ST77XX_BLUE
#define COL_OK       ST77XX_GREEN

static void tftKickReset() {
    pinMode(TFT_RST_PIN, OUTPUT);
    digitalWrite(TFT_RST_PIN, LOW);  delay(20);
    digitalWrite(TFT_RST_PIN, HIGH); delay(120);
}

void display_init() {
    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, VEXT_ACTIVE_LEVEL);
    pinMode(TFT_BL_PIN, OUTPUT); digitalWrite(TFT_BL_PIN, HIGH);
    delay(30);
    spiLCD.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
    pinMode(TFT_CS_PIN, OUTPUT); digitalWrite(TFT_CS_PIN, HIGH);
    tftKickReset();
    tft.initR(INITR_MINI160x80);
    tft.setSPISpeed(10000000);
    tft.setRotation(1);
    tft.setTextWrap(false);
    tft.fillScreen(COL_BG);
}

void display_update(uint32_t cycles, uint32_t auth_txs) {
    tft.fillScreen(COL_BG);

    tft.setCursor(0, 0);
    tft.setTextSize(1);
    tft.setTextColor(COL_TITLE, COL_BG);
    tft.print("DRIP SIGNER");
    tft.drawFastHLine(0, 10, 160, COL_LINE);

    tft.setCursor(0, 14);
    tft.setTextColor(COL_TEXT, COL_BG);
    tft.print("UAS:");
    tft.setTextColor(COL_HILITE, COL_BG);
    tft.print(LEGIT_UAS_ID);

    tft.setCursor(0, 26);
    tft.setTextColor(COL_TEXT, COL_BG);
    tft.print("OP: ");
    tft.setTextColor(COL_HILITE, COL_BG);
    tft.print(LEGIT_OP_ID);

    char buf[32];
    tft.setCursor(0, 38);
    tft.setTextColor(COL_INFO, COL_BG);
    snprintf(buf, sizeof(buf), "cycles=%lu", (unsigned long)cycles);
    tft.print(buf);

    tft.setCursor(0, 50);
    tft.setTextColor(COL_OK, COL_BG);
    snprintf(buf, sizeof(buf), "auth TX=%lu", (unsigned long)auth_txs);
    tft.print(buf);

    tft.setCursor(0, 64);
    tft.setTextColor(COL_FOOTER, COL_BG);
    tft.print("HMAC-SHA256 (17B)");
}

// =============================================================================
//  ===== OLED SSD1306 (Heltec WiFi LoRa 32 V4) =====
// =============================================================================
#else  // BOARD_WIFI_LORA_32_V4

#include <U8g2lib.h>

// U8g2 em software I2C (hardware I2C tambem funciona, mas SW eh mais portavel)
static U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(
    U8G2_R0,
    /* clock=*/ OLED_SCL_PIN,
    /* data =*/ OLED_SDA_PIN,
    /* reset=*/ OLED_RST_PIN
);

void display_init() {
    // Vext LOW = ligado na V4
    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, VEXT_ACTIVE_LEVEL);
    delay(50);

    // Reset manual do OLED
    pinMode(OLED_RST_PIN, OUTPUT);
    digitalWrite(OLED_RST_PIN, LOW);  delay(20);
    digitalWrite(OLED_RST_PIN, HIGH); delay(20);

    u8g2.begin();
    u8g2.setContrast(255);
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 10, "DRIP SIGNER booting");
    u8g2.sendBuffer();
}

void display_update(uint32_t cycles, uint32_t auth_txs) {
    u8g2.clearBuffer();

    // Titulo
    u8g2.setFont(u8g2_font_7x13B_tf);
    u8g2.drawStr(0, 12, "DRIP SIGNER");
    u8g2.drawHLine(0, 15, 128);

    // Corpo com fonte menor
    u8g2.setFont(u8g2_font_5x7_tf);
    char buf[32];

    // Truncamos UAS_ID se for longo (max 18 chars na fonte 5x7 em 128px)
    snprintf(buf, sizeof(buf), "UAS:%.18s", LEGIT_UAS_ID);
    u8g2.drawStr(0, 26, buf);

    snprintf(buf, sizeof(buf), "OP :%.18s", LEGIT_OP_ID);
    u8g2.drawStr(0, 36, buf);

    snprintf(buf, sizeof(buf), "cycles=%lu", (unsigned long)cycles);
    u8g2.drawStr(0, 48, buf);

    snprintf(buf, sizeof(buf), "authTX=%lu", (unsigned long)auth_txs);
    u8g2.drawStr(0, 58, buf);

    // Indicador TX piscante no canto direito
    static bool blink = false;
    blink = !blink;
    if (blink) {
        u8g2.drawBox(120, 52, 6, 6);
    }

    u8g2.sendBuffer();
}

#endif
