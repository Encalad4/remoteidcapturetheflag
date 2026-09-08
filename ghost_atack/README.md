# HTIT-Tracker V1.2 — Remote ID Simulator (5 UAV)

Simulador de **Remote ID** (ASTM F3411-19 / OpenDroneID) para a placa
**Heltec Wireless Tracker V1.2**. Transmite simultaneamente a identidade
de **5 drones fictícios** via BLE4 Legacy Advertising (NimBLE), com
posições circulares ao redor de **Daytona Beach, FL**.

---

## ⚠️ AVISO LEGAL

Este firmware transmite quadros OpenDroneID com identidades **fictícias**.

**USE APENAS em:**
- Laboratório RF isolado / gaiola de Faraday
- Testes de receptores / sniffers (Drone Scanner, OpenDroneID Receiver, DragonSync)
- Pesquisa de segurança e contra-drone

Transmitir Remote ID falso no espectro aberto pode violar regulamentos da
**FAA** (EUA), **EASA** (EU), **ANAC/ANATEL** (Brasil) e equivalentes.
**A responsabilidade pelo uso é do operador.**

---

## Hardware

| Item            | Especificação                                  |
|-----------------|------------------------------------------------|
| Placa           | Heltec Wireless Tracker V1.2 (HTIT-Tracker)    |
| SoC             | ESP32-S3FN8 (dual-core, 240 MHz)               |
| Display         | TFT ST7735 0.96" 160×80 (FSPI)                 |
| GNSS            | UC6580 (não usado neste projeto)               |
| LoRa            | SX1262 (não usado neste projeto)               |
| Rádio usado     | Bluetooth LE 4.x (advertising)                 |

### Pinagem (extraída do projeto RID_1 já validado)

| Sinal         | GPIO |
|---------------|------|
| VEXT_CTRL     | 3 (HIGH = liga periferia) |
| TFT_CS        | 38   |
| TFT_DC        | 40   |
| TFT_RST       | 39   |
| TFT_SCLK      | 41   |
| TFT_MOSI      | 42   |
| TFT_BL        | 21 (HIGH = backlight ON) |

---

## Estrutura do projeto

```
HTIT_RemoteID_Sim/
├── platformio.ini              # Configuração do PlatformIO
├── extra_script_fetch_odid.py  # Baixa opendroneid.c/h no 1º build
├── include/
│   ├── config.h                # Pinagem + parâmetros
│   ├── drones.h                # struct FakeDrone
│   ├── rid_ble.h               # API do transmissor
│   └── display.h               # API do TFT
├── src/
│   ├── main.cpp                # Loop principal
│   ├── drones.cpp              # Dados dos 5 UAVs
│   ├── rid_ble.cpp             # Encoder OpenDroneID + NimBLE
│   └── display.cpp             # ST7735 via FSPI
├── lib/
│   └── OpenDroneID/            # Recebe opendroneid.c/h auto
└── .vscode/                    # Configs do editor
```

---

## Bibliotecas utilizadas

Instaladas automaticamente via `lib_deps`:

```
h2zero/NimBLE-Arduino           (BLE mais leve/estável que BLEDevice)
adafruit/Adafruit ST7735 and ST7789 Library
adafruit/Adafruit GFX Library
adafruit/Adafruit BusIO
```

> **Nota**: Não usamos a lib `Heltec_ESP32` porque ela arrasta drivers de
> LoRa/Touch/Accel que exigem macros do BSP Arduino-Heltec (`HELTEC_BOARD`,
> `SLOW_CLK_TPYE`, `RADIO_NSS`...), o que quebra o build no PlatformIO.
> Falamos direto com o ST7735 via Adafruit, exatamente como no projeto
> RID_1 que já funciona na sua placa.

---

## Setup rápido

### 1. Pré-requisitos
- **VSCode** + extensão **PlatformIO IDE**
- Driver USB-Serial (CP210x / CH340 conforme sua placa)

### 2. Abrir o projeto
```bash
cd HTIT_RemoteID_Sim
code .
```

### 3. Build e upload

Os arquivos da lib OpenDroneID são baixados **automaticamente** no
primeiro build. Com a placa conectada via USB-C, pressione
**USER + RST → solte RST → solte USER** para entrar em modo download:

```bash
pio run -t upload
pio device monitor
```

Ou use os botões da toolbar do PlatformIO no VSCode (✓ build, → upload, 🔌 monitor).

### 4. (Alternativa) Baixar OpenDroneID manualmente
Se o script falhar por falta de internet na hora do build:

```bash
cd lib/OpenDroneID
curl -O https://raw.githubusercontent.com/opendroneid/opendroneid-core-c/master/libopendroneid/opendroneid.h
curl -O https://raw.githubusercontent.com/opendroneid/opendroneid-core-c/master/libopendroneid/opendroneid.c
```

---

## O que aparece no display

```
RID SIM - Daytona        (verde - título fixo)
────────────────────
TX# 248                  (contador total)
UAVs: 5                  (número de drones)
Cur: UAV3 OPID           (UAV atual + tipo de msg)
29.2108,-81.0228         (coordenadas base)
BLE4 OpenDroneID         (rodapé)
```

- `TX#` — contador global de transmissões
- `UAV N` — qual drone acabou de transmitir
- `BASIC / LOC / SYS / OPID` — qual das 4 mensagens OpenDroneID

---

## Como verificar no receptor

Instale em um celular Android próximo:
- **Drone Scanner** (Dronetag) — Play Store
- **OpenDroneID OSM** — Play Store

Você deve ver os 5 drones aparecerem com seus Serial Numbers
(`ANSI123456000000{1..5}`) e Operator IDs (`OP-DYT-00{1..5}`), todos voando
em órbitas circulares próximas a Daytona Beach.

---

## Ajustes comuns

| O que mudar          | Onde                                          |
|----------------------|-----------------------------------------------|
| Posição base         | `include/config.h` → `BASE_LAT`, `BASE_LON`   |
| Nº de drones         | `include/config.h` → `NUM_DRONES` + editar `src/drones.cpp` |
| Taxa de TX           | `include/config.h` → `TX_INTERVAL_MS`         |
| Potência BLE         | `include/config.h` → `BLE_TX_POWER`           |
| Rotas / altitudes    | `src/drones.cpp` (offsets e headings)         |

---

## Licença

- Código do projeto: MIT
- Biblioteca OpenDroneID: Apache 2.0 (Intel Corporation)
- Bibliotecas Adafruit: BSD
- NimBLE-Arduino: Apache 2.0
