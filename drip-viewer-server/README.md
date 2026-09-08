# DRIP-Lite Viewer (backend Python + frontend web)

Versão **Python + WebSocket** do viewer. Substitui a abordagem anterior
baseada em Web Bluetooth (que tem problemas sérios no Chrome Linux).

## Arquitetura

```
┌──────────────┐   BLE      ┌──────────────┐  WebSocket  ┌──────────────┐
│ ESP32 Signer │ ─────────▶ │  scanner.py  │ ──────────▶ │   Browser    │
│ ESP32 Sim    │            │  (bleak)     │   JSON      │  viewer.html │
│ Bwine module │            │  + aiohttp   │             │              │
└──────────────┘            └──────────────┘             └──────────────┘
```

O Python faz o trabalho pesado: scan BLE via BlueZ, decodifica pacotes
OpenDroneID, valida HMAC-SHA256 do DRIP-Lite, classifica como TRUSTED /
PLAIN_RID / FORGED / REPLAYED. O navegador apenas renderiza.

## Vantagens

- **Funciona em qualquer navegador** (Firefox, Chrome, Safari, mobile)
- **Zero flags experimentais**
- **Zero diálogos de pareamento**
- **Zero limitações Web Bluetooth** (que no Linux é experimental e falha)
- Validação HMAC em Python puro (`hmac.compare_digest` da stdlib)

## Requisitos

- Linux com BlueZ rodando (`systemctl status bluetooth` → active)
- Python 3.9+
- Usuário com permissão de acesso ao adaptador BLE

## Instalação

```bash
cd drip-viewer-server
pip install -r requirements.txt
```

Se preferir virtualenv:

```bash
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

## Permissão para escanear BLE sem sudo

O `bleak` usa D-Bus do BlueZ, que normalmente exige que seu usuário esteja
no grupo `bluetooth`:

```bash
sudo usermod -aG bluetooth $USER
# faça logout/login para pegar o grupo novo
groups   # deve listar 'bluetooth'
```

Alternativa: rodar com `sudo python3 scanner.py` (não recomendado).

## Uso

```bash
python3 scanner.py
```

Saída esperada:

```
17:38:52 I  HTTP/WS ouvindo em http://localhost:8000
17:38:52 I  BLE scan iniciado (Ctrl+C para parar)
17:38:54 I  novo UAV: C2:AA:BB:CC:DD:01
17:38:54 I  WS cliente conectado (1 total)
...
```

Abra **qualquer navegador** em http://localhost:8000 — vai conectar sozinho
no WebSocket e mostrar os cards em tempo real.

## Classificação

| Badge          | Critério |
|----------------|----------|
| 🟢 TRUSTED     | ODID com Auth Message, HMAC válido, timestamp fresco |
| 🟡 PLAIN RID   | ODID sem Auth Message (phantom/simulador) |
| 🔴 FORGED      | ODID com Auth Message mas HMAC inválido (clone) |
| 🟠 REPLAYED    | HMAC válido mas timestamp fora da janela de ±120s |

## Chave HMAC compartilhada

Está hardcoded em `scanner.py` (no topo, constante `HMAC_KEY`) e
**deve ser idêntica** à que está em `HTIT_RID_Signer/include/config.h`
(macro `HMAC_KEY_BYTES`).

Se quiser trocar a chave:
1. Edite `HMAC_KEY` no `scanner.py`
2. Edite `HMAC_KEY_BYTES` em `include/config.h` do signer
3. Reflashe o firmware

## Portas

- **8000** — HTTP (serve index.html, viewer.js) e WebSocket em `/ws`

Se a porta estiver ocupada, edite `HTTP_PORT` em `scanner.py`.

## Problemas comuns

### "Permission denied" ao iniciar scan
→ Usuário não está no grupo `bluetooth`. Veja seção acima.

### "Adapter not found" ou "No default adapter"
→ BlueZ não está rodando: `sudo systemctl start bluetooth`

### Vejo UAVs no Drone Scanner Android mas nada aparece no viewer
→ Alguma interferência BLE. Verifique `bluetoothctl show` — `Powered: yes`?
→ Tente rodar `sudo btmon | grep fffa` enquanto os drones estão ligados.
   Se aparecer, é porque o BlueZ está recebendo mas o bleak não entrega;
   me diga o resultado.

### "Address already in use" ao iniciar scanner.py
→ Já tem outro processo Python rodando. Mate com `killall python3` ou
   mude `HTTP_PORT`.

## Licença

MIT. `bleak` é MIT, `aiohttp` é Apache 2.0.
