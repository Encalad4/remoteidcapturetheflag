/*
 * =============================================================================
 *  display.cpp - RID Simulator UI
 *  Dual-board: TFT ST7735 (V1.2) ou OLED SSD1306 (V4)
 * =============================================================================
 */
#include <Arduino.h>
#include "config.h"
#include "display.h"

static const char* MSG_NAMES[] = {"BASIC", "LOC", "SYS", "OPID"};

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

static void tftKickReset() {
    pinMode(TFT_RST_PIN, OUTPUT);
    digitalWrite(TFT_RST_PIN, LOW);  delay(20);
    digitalWrite(TFT_RST_PIN, HIGH); delay(120);
}

void display_init() {
    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, VEXT_ACTIVE_LEVEL);
    pinMode(TFT_BL_PIN, OUTPUT);
    digitalWrite(TFT_BL_PIN, HIGH);
    delay(30);

    spiLCD.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
    pinMode(TFT_CS_PIN, OUTPUT);
    digitalWrite(TFT_CS_PIN, HIGH);
    tftKickReset();

    tft.initR(INITR_MINI160x80);
    tft.setSPISpeed(10000000);
    tft.setRotation(1);
    tft.setTextWrap(false);
    tft.fillScreen(COL_BG);

    Serial.println(F("[TFT] ST7735 160x80 via FSPI @10MHz"));

    tft.setCursor(0, 0);
    tft.setTextSize(1);
    tft.setTextColor(COL_TITLE);
    tft.print("RID SIM - Daytona");
    tft.drawFastHLine(0, 10, 160, COL_LINE);

    tft.setCursor(0, 14);
    tft.setTextColor(COL_TEXT);
    tft.print("Iniciando...");
}

void display_update(uint32_t tx_count, uint8_t drone_idx, uint8_t msg_type_idx) {
    tft.fillRect(0, 12, 160, 68, COL_BG);
    tft.drawFastHLine(0, 10, 160, COL_LINE);
    tft.setTextSize(1);
    tft.setTextWrap(false);

    tft.setCursor(0, 14);
    tft.setTextColor(COL_TEXT);
    char line[32];
    snprintf(line, sizeof(line), "TX# %lu", (unsigned long)tx_count);
    tft.print(line);

    tft.setCursor(0, 26);
    tft.setTextColor(COL_TEXT);
    tft.print("UAVs: ");
    tft.setTextColor(COL_HILITE);
    tft.print(NUM_DRONES);

    tft.setCursor(0, 38);
    tft.setTextColor(COL_TEXT); tft.print("Cur: ");
    tft.setTextColor(COL_HILITE);
    snprintf(line, sizeof(line), "UAV%d %s", drone_idx + 1, MSG_NAMES[msg_type_idx]);
    tft.print(line);

    tft.setCursor(0, 50);
    tft.setTextColor(COL_INFO);
    snprintf(line, sizeof(line), "%.4f,%.4f", BASE_LAT, BASE_LON);
    tft.print(line);

    tft.setCursor(0, 64);
    tft.setTextColor(COL_FOOTER);
    tft.print("BLE4 OpenDroneID");
}

// =============================================================================
//  ===== OLED SSD1306 (Heltec WiFi LoRa 32 V4) =====
// =============================================================================
#else  // BOARD_WIFI_LORA_32_V4

#include <U8g2lib.h>

static U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(
    U8G2_R0,
    /* clock=*/ OLED_SCL_PIN,
    /* data =*/ OLED_SDA_PIN,
    /* reset=*/ OLED_RST_PIN
);

void display_init() {
    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, VEXT_ACTIVE_LEVEL);
    delay(50);

    pinMode(OLED_RST_PIN, OUTPUT);
    digitalWrite(OLED_RST_PIN, LOW);  delay(20);
    digitalWrite(OLED_RST_PIN, HIGH); delay(20);

    u8g2.begin();
    u8g2.setContrast(255);
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 10, "PHANTOM SIM booting");
    u8g2.sendBuffer();

    Serial.println(F("[OLED] SSD1306 128x64 @I2C"));
}

void display_update(uint32_t tx_count, uint8_t drone_idx, uint8_t msg_type_idx) {
    u8g2.clearBuffer();

    // Titulo
    u8g2.setFont(u8g2_font_7x13B_tf);
    u8g2.drawStr(0, 12, "PHANTOM SIM");
    u8g2.drawHLine(0, 15, 128);

    // Corpo
    u8g2.setFont(u8g2_font_5x7_tf);
    char buf[32];

    snprintf(buf, sizeof(buf), "UAVs: %d", NUM_DRONES);
    u8g2.drawStr(0, 26, buf);

    snprintf(buf, sizeof(buf), "cur: UAV%d %s", drone_idx + 1, MSG_NAMES[msg_type_idx]);
    u8g2.drawStr(0, 36, buf);

    snprintf(buf, sizeof(buf), "TX: %lu", (unsigned long)tx_count);
    u8g2.drawStr(0, 48, buf);

    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, "BLE4 OpenDroneID");

    // TX blink
    static bool blink = false;
    blink = !blink;
    if (blink) u8g2.drawBox(120, 52, 6, 6);

    u8g2.sendBuffer();
}

#endif
