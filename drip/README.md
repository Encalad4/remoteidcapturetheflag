# HTIT-Tracker V1.2 — DRIP-Lite Signer

Transmissor de Remote ID autenticado via HMAC-SHA256 (DRIP-Lite,
didático). Complementa `HTIT_RemoteID_Sim` (phantom) e
`HTIT_RemoteID_Clone` (clone) mostrando como seria Remote ID com
autenticação criptográfica.

## Como funciona

A cada 500 ms (ciclo de 5 slots × 100 ms), o UAV transmite:

| Slot | Mensagem ASTM F3411 | Tamanho |
|---|---|---|
| 1 | Basic ID (MsgType 0x0) | 25 B |
| 2 | Location (MsgType 0x1) | 25 B |
| 3 | System (MsgType 0x4) | 25 B |
| 4 | Operator ID (MsgType 0x5) | 25 B |
| 5 | Authentication (MsgType 0x2, AuthType 0x0A DRIP-Lite) | 25 B |

A Authentication Message do slot 5 assina a Location do slot 2 do mesmo
ciclo:

```
mensagem_assinada = timestamp(4B) || counter(2B) || location_encoded(25B)
HMAC = HMAC-SHA256(chave_compartilhada, mensagem_assinada)
AuthMsg = [0x22][0x0A][timestamp][counter][HMAC truncado 17B]
```

## Identidade do UAV legítimo

Configurado em `include/config.h`:

```cpp
LEGIT_UAS_ID = "DRIP-DEMO-CS538"
LEGIT_OP_ID  = "OP-PROF-CS538-001"
MAC          = 02:AA:BB:CC:DD:01
```

A chave HMAC-SHA256 de 32 bytes (`HMAC_KEY_BYTES`) é compartilhada com
o web viewer `drip-viewer/viewer.js`. Se você alterar a chave no
firmware, altere também no viewer — senão toda validação falha
(resultado correto, porém chato).

## Build e flash

```bash
cd HTIT_RID_Signer
pio run -t upload
pio device monitor
```

No monitor serial você deve ver:

```
[BLE] Signer Bluedroid pronto.
[TX] slot=0 loc_ctr=1    <- BASIC
[TX] slot=1 loc_ctr=1    <- LOCATION
[TX] slot=2 loc_ctr=1    <- SYSTEM
[TX] slot=3 loc_ctr=1    <- OPERATOR
[TX] slot=4 loc_ctr=1    <- AUTH (assina Location counter=1)
[TX] slot=0 loc_ctr=1    <- ciclo novo
[TX] slot=1 loc_ctr=2
...
```

## Roteiro de demo em aula

1. Ligar apenas o Signer → abrir o viewer → card fica  TRUSTED
2. Ligar o simulador de 5 phantoms (`HTIT_RemoteID_Sim`) → 5 cards  NO AUTH
3. Ligar o clonador (`HTIT_RemoteID_Clone`) → escolher clonar o
   Signer → card do clone fica  FORGED porque tem Auth mas o
   HMAC não bate (o clone não tem a chave privada)

O contraste visual é o ponto pedagógico: mesmo UAS_ID, mesmo MAC,
mas o receptor distingue legítimo de clonado graças à chave HMAC.

## Limitações didáticas (propositais)

- HMAC é simétrico → qualquer um com a chave forja. Isso serve para
  introduzir o problema que Ed25519 + PKI resolve (DRIP real).
- Chave hardcoded → sem distribuição segura. DRIP real usa DNS.
- Sem revogação → uma chave vazada nunca é invalidada.
- Timestamp aproximado → sem RTC real. A placa usa `millis()/1000 +
  offset fixo` e o viewer valida drift relativo, não absoluto.
- 17 bytes de HMAC → truncamento para caber em BLE4 Legacy. Reduz
  de 2^256 para 2^136 o espaço — ainda inviável por força bruta, mas
  não é o ideal de uma aplicação real.

## Licença

MIT. OpenDroneID é Apache 2.0.
