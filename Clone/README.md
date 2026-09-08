# HTIT-Tracker V1.2 — Remote ID Cloner

Ferramenta de pesquisa para **detectar, selecionar e clonar**
quadros Remote ID (ASTM F3411-19 / OpenDroneID) via BLE4 Legacy
Advertising, na placa **Heltec Wireless Tracker V1.2**.

---

## ⚠️⚠️ AVISO LEGAL SÉRIO ⚠️⚠️

**Clonar Remote ID de uma aeronave que não é sua é muito diferente de
transmitir IDs fictícios.**

Pode violar:
- **EUA — FAA 14 CFR Part 89** (Remote ID)
- **EUA — 18 U.S.C. § 32(a)** (destruição/interferência em aeronave)
- **UE — EASA 2019/945 + 2019/947**
- **Brasil — ANAC RBAC-E 94 / Lei 7.565/86**
- Legislação equivalente em outras jurisdições

E pode configurar:
- Impersonação de operador/aeronave
- Obstrução/interferência com investigações
- Prejuízo doloso a terceiros

**USE APENAS em:**
1. **Laboratório RF isolado** (gaiola de Faraday, célula blindada)
2. **Pesquisa acadêmica / contra-drone autorizada** com aprovação
   documentada
3. **Seus próprios drones** (validação de cadeia de RID própria)
4. **Desenvolvimento de receptores** (você opera tanto o TX quanto
   o RX de teste)

**Por padrão**, o firmware adiciona o prefixo `CLONE-` ao UAS_ID
transmitido. Isso é **intencional** — torna o clone distinguível
do drone real para qualquer receptor. Se você remover esse prefixo
(editando `CLONE_PREFIX` em `include/config.h`), você assume
integralmente a responsabilidade.

---

## Hardware

Heltec Wireless Tracker V1.2 (HTIT-Tracker), igual à versão simuladora.

**Pinos usados:**

| Sinal         | GPIO |
|---------------|------|
| VEXT_CTRL     | 3 (HIGH = ON) |
| TFT_CS        | 38   |
| TFT_DC        | 40   |
| TFT_RST       | 39   |
| TFT_SCLK      | 41   |
| TFT_MOSI      | 42   |
| TFT_BL        | 21   |
| **USER_BTN**  | **0** (ativo em LOW) |

---

## Interface

**Um único botão** (USER, GPIO 0). Dois gestos:

- **SHORT press** (< 800 ms) → confirmar / avançar / navegar
- **LONG press** (≥ 800 ms) → cancelar / voltar / selecionar

### Fluxo de estados

```
  ┌──────────────┐
  │  SCANNING    │  ← escuta BLE, lista UAVs
  │  SHORT: next │
  │  LONG: pick  │
  └──────┬───────┘
         │ LONG (selecionou UAV)
         ▼
  ┌────────────────────┐
  │  CONFIRM_CLONE     │  "Clonar?"
  │  SHORT: sim        │
  │  LONG: cancela     │──┐
  └──────┬─────────────┘  │
         │ SHORT           │
         ▼                 │
  ┌────────────────────┐  │
  │  READY_TO_TX       │  │
  │  "Iniciar TX?"     │  │
  │  SHORT: sim        │  │
  │  LONG: cancela     │──┤
  └──────┬─────────────┘  │
         │ SHORT           │
         ▼                 │
  ┌──────────────────────┐│
  │  TRANSMITTING        ││
  │  Transmite clone 2Hz ││
  │  LONG: parar         ││
  └──────┬───────────────┘│
         │ LONG            │
         ▼                 │
  ┌────────────────────┐  │
  │  STOPPED           │  │
  │  SHORT: voltar scan│──┘
  │  LONG: retomar TX  │
  └────────────────────┘
```

---

## Telas

**Scanning:**
```
RID SNIFFER    3 UAV
─────────────────────
> 33:44:01 r=-72
  UAV 2
  UAV 3

ID:ANSI1234560000001
SHORT:next LONG:pick
```

**Confirm / Ready:**
```
UAV DETECTADO
─────────────────────
02:11:22:33:44:01
ID:ANSI1234560000001
OP:OP-DYT-001
29.211,-81.023 60m
─────────────────────
Clonar? S:sim L:nao
```

**Transmitting:**
```
TRANSMITINDO CLONE   (vermelho)
─────────────────────
02:11:22:33:44:01
ID:ANSI1234560000001
OP:OP-DYT-001
TX# 248
─────────────────────
LONG: parar
```

---

## Arquitetura

```
HTIT_RemoteID_Clone/
├── platformio.ini
├── extra_script_fetch_odid.py       # baixa opendroneid.c/h automaticamente
├── include/
│   ├── config.h                     # pinos + CLONE_PREFIX
│   ├── uav_record.h                 # struct UavRecord
│   ├── button.h / ble_base.h
│   ├── display.h / rid_sniffer.h / rid_tx.h
├── src/
│   ├── main.cpp                     # máquina de estados
│   ├── button.cpp                   # botão c/ debounce + short/long
│   ├── ble_base.cpp                 # Bluedroid init compartilhado
│   ├── rid_sniffer.cpp              # scan BLE + decode ODID
│   ├── rid_tx.cpp                   # transmite o clone
│   └── display.cpp                  # UI do TFT
└── lib/
    └── OpenDroneID/                 # baixado automaticamente
```

---

## O que é clonado

| Campo         | Fonte                    | Observação |
|---------------|--------------------------|-----------|
| MAC BLE       | MAC do UAV original      | aplicado como Static Random Address |
| UAS_ID (SN)   | BasicID original         | **com prefixo `CLONE-`** |
| Operator ID   | OperatorID original      | idêntico |
| Latitude/Lon  | Location original        | levemente animada |
| Altitude      | Location original        | idêntica |
| UA Type       | BasicID original         | idêntico |

Se algum campo não foi capturado antes da seleção (ex: o alvo ainda
não enviou Operator ID), o clone usa `"UNKNOWN"` no lugar.

---

## Setup

### Pré-requisitos
- VSCode + extensão **PlatformIO IDE**
- Driver USB-Serial

### Build

```bash
cd HTIT_RemoteID_Clone
pio run -t upload
pio device monitor
```

Modo download: **USER + RST → solta RST → solta USER**.

### Primeiro build
O script `extra_script_fetch_odid.py` baixa automaticamente
`opendroneid.c/.h` para `lib/OpenDroneID/`. Se você já estiver
offline ou o download falhar:

```bash
cd lib/OpenDroneID
curl -O https://raw.githubusercontent.com/opendroneid/opendroneid-core-c/master/libopendroneid/opendroneid.h
curl -O https://raw.githubusercontent.com/opendroneid/opendroneid-core-c/master/libopendroneid/opendroneid.c
```

---

## Ajustes comuns

| O que mudar              | Onde                                           |
|--------------------------|------------------------------------------------|
| Prefixo `CLONE-`         | `include/config.h` → `CLONE_PREFIX`            |
| Taxa TX                  | `include/config.h` → `TX_INTERVAL_MS`          |
| Potência BLE             | `include/config.h` → `BLE_TX_POWER`            |
| Timeout de "visível"     | `include/config.h` → `SCAN_VISIBLE_MS`         |
| Tempo do clique longo    | `include/config.h` → `BTN_LONG_PRESS_MS`       |

---

## Licença

- Projeto: MIT
- OpenDroneID: Apache 2.0 (Intel Corporation)
- Adafruit ST7735/GFX: BSD
