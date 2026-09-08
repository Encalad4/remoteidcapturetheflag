# DRIP Demo Firmware — Dual Board Support (V1.2 + V4)

This folder contains the three firmwares of the DRIP-Lite demo, adapted
to compile for **both** Heltec boards:

- **Heltec Wireless Tracker V1.2** (HTIT-Tracker, TFT ST7735 160×80)
- **Heltec WiFi LoRa 32 V4** (HTIT-WB32LAF V4.3, OLED SSD1306 128×64)

The same source code compiles for either board — the only difference is
the `build_flags` you select.

## How to build and upload

Each firmware has its own PlatformIO project. Go into the one you want
and run the right env:

### DRIP (the DRIP-Lite signer — 1 UAV with HMAC auth)

```bash
cd drip

# For the old Wireless Tracker V1.2:
pio run -e drip_signer_v1_2 -t upload

# For the new WiFi LoRa 32 V4:
pio run -e drip_signer_v4 -t upload
```

### ghost (5 phantom UAVs)

```bash
cd ghost

pio run -e rid_sim_v1_2 -t upload
# or
pio run -e rid_sim_v4 -t upload
```

### clone (scanner + cloner)

```bash
cd clone

pio run -e cloner_v1_2 -t upload
# or
pio run -e cloner_v4 -t upload
```

## What's different between V1.2 and V4

| Item            | V1.2 (Wireless Tracker)     | V4 (WiFi LoRa 32 V4)         |
|-----------------|-----------------------------|------------------------------|
| MCU             | ESP32-S3FN8 (8 MB flash)    | ESP32-S3R2 (16 MB + 2 MB PSRAM) |
| **Display**     | **TFT ST7735 160×80 (SPI)** | **OLED SSD1306 128×64 (I2C)** |
| **Vext**        | **GPIO 3, HIGH = ON**       | **GPIO 36, LOW = ON** ⚠️     |
| USER button     | GPIO 0                      | GPIO 0 (same)                |
| LoRa SX1262     | NSS=8, SCK=9, MOSI=10, ...  | Identical (not used by demo) |
| BLE stack       | Bluedroid                   | Bluedroid (same)             |
| USB             | CP2102 → `/dev/ttyUSB*`     | Native USB → `/dev/ttyACM*`  |

**The BLE code is 100% the same** on both boards. Only the display
code and the Vext pin differ, and both are handled by `#ifdef` in
`config.h` and `display.cpp`.

## First-time flash on a V4

The V4 uses **native USB CDC**, which is slightly different from the
V1.2. If the upload fails with "timed out" or "no serial data", put
the board in manual download mode:

1. Hold the **USER** button
2. Press and release **RST**
3. Release **USER**

Then retry the upload.

## Expected display output (V4 / OLED)

### DRIP Signer (V4)

```
 DRIP SIGNER
 ─────────────
 UAS:DRIP-DEMO-GENUINE01
 OP :OP-PROF-CRYPTO-001
 cycles=42
 authTX=42               ▪
```

### Phantom Sim (V4)

```
 PHANTOM SIM
 ─────────────
 UAVs: 5
 cur: UAV3 LOC
 TX: 1234                ▪
 BLE4 OpenDroneID
```

### Cloner — scanning (V4)

```
 SCAN  3UAV
 ─────────────
 > C2:AA:BB:01 r=-42
   UAV 2
   UAV 3
 ID:DRIP-DEMO-GENUINE01
 SHORT:next LONG:pick
```

### Cloner — transmitting (V4)

```
 CLONE TX        (blinking)
 ─────────────
 C2:AA:BB:CC:DD:01
 ID:CLONE-DRIP-DEMO-GENUINE01
 TX# 128
 LONG: stop
```

## Fonts & libraries (V4 only)

The V4 builds use the **U8g2** library (`olikraus/U8g2`). PlatformIO
installs it automatically on first build. Fonts used:

- `u8g2_font_7x13B_tf` — titles
- `u8g2_font_5x7_tf` — body
- `u8g2_font_4x6_tf` — footers

## Troubleshooting

### "U8g2lib.h: No such file or directory"
→ You accidentally built with the V1.2 env but your code is calling
  U8g2 directly. Don't do that — use the `display_*()` API only.

### Screen stays black on V4
→ Most likely Vext polarity. Double-check that
  `digitalWrite(VEXT_CTRL_PIN, LOW);` is what's running (we use
  `VEXT_ACTIVE_LEVEL` which is `LOW` for V4).

### V4 upload succeeds but board doesn't boot
→ Press RST once. Some ESP32-S3 boards need a reset after native-USB
  upload.

### "Timed out waiting for packet header" on V4
→ Manual download mode: hold USER, press+release RST, release USER.
  Then `pio run -e ..._v4 -t upload` again.
