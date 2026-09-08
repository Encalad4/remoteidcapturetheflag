/*
 * =============================================================================
 *  display.cpp - Cloner UI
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
#define COL_WARN     ST77XX_RED
#define COL_OK       ST77XX_GREEN
#define COL_LINE     ST77XX_BLUE
#define COL_DIM      0x8410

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
}

static void header(const char* title, uint16_t color) {
    tft.fillRect(0, 0, 160, 11, COL_BG);
    tft.setCursor(0, 0);
    tft.setTextSize(1);
    tft.setTextColor(color, COL_BG);
    tft.print(title);
    tft.drawFastHLine(0, 10, 160, COL_LINE);
}

static void printMac(int x, int y, const uint8_t* mac, uint16_t color) {
    char buf[20];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    tft.setCursor(x, y);
    tft.setTextColor(color, COL_BG);
    tft.print(buf);
}

void display_scanning(int visible_count, int selected_index,
                      const UavRecord* selected_uav) {
    tft.fillScreen(COL_BG);
    char title[24];
    snprintf(title, sizeof(title), "RID SNIFFER    %d UAV", visible_count);
    header(title, COL_TITLE);

    if (visible_count == 0) {
        tft.setCursor(0, 20); tft.setTextColor(COL_DIM, COL_BG);
        tft.print("escutando...");
        tft.setCursor(0, 32); tft.setTextColor(COL_INFO, COL_BG);
        tft.print("aproxime um drone");
        tft.setCursor(0, 64); tft.setTextColor(COL_DIM, COL_BG);
        tft.print("SHORT: refresh");
        return;
    }

    const int kLineH = 10;
    const int kMax = 4;
    int start = 0;
    if (selected_index >= kMax) start = selected_index - (kMax - 1);
    for (int i = 0; i < kMax; i++) {
        int idx = start + i;
        if (idx >= visible_count) break;
        int y = 14 + i * kLineH;
        bool sel = (idx == selected_index);
        tft.setTextColor(sel ? COL_HILITE : COL_TEXT, COL_BG);
        tft.setCursor(0, y);
        tft.print(sel ? ">" : " ");
        if (selected_uav && sel) {
            char buf[24];
            snprintf(buf, sizeof(buf), "%02X:%02X:%02X r=%d",
                     selected_uav->mac[3], selected_uav->mac[4],
                     selected_uav->mac[5], selected_uav->rssi);
            tft.setCursor(10, y); tft.print(buf);
            if (selected_uav->has_basic_id && selected_uav->uas_id[0]) {
                tft.setCursor(0, 58);
                tft.setTextColor(COL_INFO, COL_BG);
                char sn[24];
                snprintf(sn, sizeof(sn), "ID:%.18s", selected_uav->uas_id);
                tft.print(sn);
            }
        } else {
            tft.setCursor(10, y);
            tft.setTextColor(sel ? COL_HILITE : COL_TEXT, COL_BG);
            char idstr[12];
            snprintf(idstr, sizeof(idstr), "UAV %d", idx + 1);
            tft.print(idstr);
        }
    }
    tft.setCursor(0, 70);
    tft.setTextColor(COL_DIM, COL_BG);
    tft.print("SHORT:next LONG:pick");
}

void display_details(const UavRecord* uav, const char* prompt) {
    tft.fillScreen(COL_BG);
    header("UAV DETECTADO", COL_TITLE);
    if (!uav) {
        tft.setCursor(0, 20); tft.setTextColor(COL_WARN, COL_BG);
        tft.print("nada selecionado");
        return;
    }
    printMac(0, 14, uav->mac, COL_INFO);
    tft.setCursor(0, 26); tft.setTextColor(COL_TEXT, COL_BG);
    if (uav->has_basic_id && uav->uas_id[0]) {
        char buf[24]; snprintf(buf, sizeof(buf), "ID:%.18s", uav->uas_id);
        tft.print(buf);
    } else { tft.setTextColor(COL_DIM, COL_BG); tft.print("ID: (sem Basic ID)"); }
    tft.setCursor(0, 36); tft.setTextColor(COL_TEXT, COL_BG);
    if (uav->has_operator && uav->op_id[0]) {
        char buf[24]; snprintf(buf, sizeof(buf), "OP:%.18s", uav->op_id);
        tft.print(buf);
    } else { tft.setTextColor(COL_DIM, COL_BG); tft.print("OP: (sem Operator)"); }
    tft.setCursor(0, 46);
    if (uav->has_location) {
        tft.setTextColor(COL_TEXT, COL_BG);
        char buf[30];
        snprintf(buf, sizeof(buf), "%.3f,%.3f %.0fm",
                 uav->lat, uav->lon, (double)uav->alt_geo_m);
        tft.print(buf);
    } else { tft.setTextColor(COL_DIM, COL_BG); tft.print("sem Location"); }
    tft.fillRect(0, 60, 160, 20, COL_BG);
    tft.drawFastHLine(0, 60, 160, COL_LINE);
    tft.setCursor(0, 64);
    tft.setTextColor(COL_HILITE, COL_BG);
    tft.print(prompt ? prompt : "SHORT:yes LONG:no");
}

void display_transmitting(const UavRecord* src, uint32_t tx_count) {
    tft.fillScreen(COL_BG);
    header("TRANSMITINDO CLONE", COL_WARN);
    if (src) {
        printMac(0, 14, src->mac, COL_WARN);
        tft.setCursor(0, 26); tft.setTextColor(COL_TEXT, COL_BG);
        char buf[24];
        snprintf(buf, sizeof(buf), "ID:%.18s",
                 src->has_basic_id ? src->uas_id : "UNKNOWN");
        tft.print(buf);
        tft.setCursor(0, 36);
        snprintf(buf, sizeof(buf), "OP:%.18s",
                 src->has_operator ? src->op_id : "UNKNOWN");
        tft.print(buf);
    }
    tft.setCursor(0, 50); tft.setTextColor(COL_INFO, COL_BG);
    char buf[24]; snprintf(buf, sizeof(buf), "TX# %lu", (unsigned long)tx_count);
    tft.print(buf);
    tft.drawFastHLine(0, 60, 160, COL_LINE);
    tft.setCursor(0, 64); tft.setTextColor(COL_DIM, COL_BG);
    tft.print("LONG: parar");
}

void display_stopped(const UavRecord*) {
    tft.fillScreen(COL_BG);
    header("TX PARADA", COL_TITLE);
    tft.setCursor(0, 26); tft.setTextColor(COL_TEXT, COL_BG);
    tft.print("Clone pausado.");
    tft.drawFastHLine(0, 60, 160, COL_LINE);
    tft.setCursor(0, 64); tft.setTextColor(COL_DIM, COL_BG);
    tft.print("SHORT:scan LONG:TX");
}

void display_info(const char* line1, const char* line2) {
    tft.fillScreen(COL_BG);
    header("INFO", COL_TITLE);
    tft.setCursor(0, 26); tft.setTextColor(COL_TEXT, COL_BG);
    if (line1) tft.print(line1);
    tft.setCursor(0, 40);
    if (line2) tft.print(line2);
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
    u8g2.drawStr(0, 10, "CLONER booting");
    u8g2.sendBuffer();
}

// Titulo + linha horizontal (altura fixa)
static void oledHeader(const char* title) {
    u8g2.setFont(u8g2_font_7x13B_tf);
    u8g2.drawStr(0, 12, title);
    u8g2.drawHLine(0, 15, 128);
}

static void fmtMacShort(char* out, size_t sz, const uint8_t* mac) {
    snprintf(out, sz, "%02X:%02X:%02X:%02X", mac[2], mac[3], mac[4], mac[5]);
}

void display_scanning(int visible_count, int selected_index,
                      const UavRecord* selected_uav) {
    u8g2.clearBuffer();

    // Header com contador
    char title[24];
    snprintf(title, sizeof(title), "SCAN  %dUAV", visible_count);
    oledHeader(title);

    u8g2.setFont(u8g2_font_5x7_tf);

    if (visible_count == 0) {
        u8g2.drawStr(0, 30, "listening...");
        u8g2.drawStr(0, 42, "bring a drone");
        u8g2.setFont(u8g2_font_4x6_tf);
        u8g2.drawStr(0, 62, "SHORT:refresh");
        u8g2.sendBuffer();
        return;
    }

    // Mostra ate 3 entradas
    const int kMax = 3;
    int start = 0;
    if (selected_index >= kMax) start = selected_index - (kMax - 1);

    for (int i = 0; i < kMax; i++) {
        int idx = start + i;
        if (idx >= visible_count) break;
        int y = 26 + i * 9;
        bool sel = (idx == selected_index);

        char buf[32];
        if (selected_uav && sel) {
            char macs[14];
            fmtMacShort(macs, sizeof(macs), selected_uav->mac);
            snprintf(buf, sizeof(buf), "> %s r=%d", macs, selected_uav->rssi);
        } else {
            snprintf(buf, sizeof(buf), "%s UAV %d", sel ? ">" : " ", idx + 1);
        }
        u8g2.drawStr(0, y, buf);
    }

    // Linha de ID na parte inferior, se disponivel
    if (selected_uav && selected_uav->has_basic_id && selected_uav->uas_id[0]) {
        char sn[32];
        snprintf(sn, sizeof(sn), "ID:%.20s", selected_uav->uas_id);
        u8g2.drawStr(0, 55, sn);
    }

    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, "SHORT:next LONG:pick");

    u8g2.sendBuffer();
}

void display_details(const UavRecord* uav, const char* prompt) {
    u8g2.clearBuffer();
    oledHeader("DETAILS");

    u8g2.setFont(u8g2_font_5x7_tf);
    if (!uav) {
        u8g2.drawStr(0, 30, "nothing selected");
        u8g2.sendBuffer();
        return;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             uav->mac[0], uav->mac[1], uav->mac[2],
             uav->mac[3], uav->mac[4], uav->mac[5]);
    u8g2.drawStr(0, 26, buf);

    if (uav->has_basic_id && uav->uas_id[0]) {
        snprintf(buf, sizeof(buf), "ID:%.20s", uav->uas_id);
    } else {
        snprintf(buf, sizeof(buf), "ID:(none)");
    }
    u8g2.drawStr(0, 36, buf);

    if (uav->has_operator && uav->op_id[0]) {
        snprintf(buf, sizeof(buf), "OP:%.20s", uav->op_id);
    } else {
        snprintf(buf, sizeof(buf), "OP:(none)");
    }
    u8g2.drawStr(0, 46, buf);

    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, prompt ? prompt : "SHORT:yes LONG:no");

    u8g2.sendBuffer();
}

void display_transmitting(const UavRecord* src, uint32_t tx_count) {
    u8g2.clearBuffer();

    // Header piscante
    static bool blink = false;
    blink = !blink;
    if (blink) {
        u8g2.drawBox(0, 0, 128, 15);
        u8g2.setDrawColor(0);
    }
    u8g2.setFont(u8g2_font_7x13B_tf);
    u8g2.drawStr(0, 12, "CLONE TX");
    if (blink) u8g2.setDrawColor(1);
    u8g2.drawHLine(0, 15, 128);

    u8g2.setFont(u8g2_font_5x7_tf);
    char buf[32];
    if (src) {
        snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
                 src->mac[0], src->mac[1], src->mac[2],
                 src->mac[3], src->mac[4], src->mac[5]);
        u8g2.drawStr(0, 26, buf);

        snprintf(buf, sizeof(buf), "ID:%.20s",
                 src->has_basic_id ? src->uas_id : "UNKNOWN");
        u8g2.drawStr(0, 36, buf);
    }

    snprintf(buf, sizeof(buf), "TX# %lu", (unsigned long)tx_count);
    u8g2.drawStr(0, 50, buf);

    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, "LONG: stop");

    u8g2.sendBuffer();
}

void display_stopped(const UavRecord*) {
    u8g2.clearBuffer();
    oledHeader("TX STOPPED");

    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, 30, "Clone paused.");

    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, "SHORT:scan LONG:TX");

    u8g2.sendBuffer();
}

void display_info(const char* line1, const char* line2) {
    u8g2.clearBuffer();
    oledHeader("INFO");

    u8g2.setFont(u8g2_font_5x7_tf);
    if (line1) u8g2.drawStr(0, 30, line1);
    if (line2) u8g2.drawStr(0, 42, line2);

    u8g2.sendBuffer();
}

#endif
