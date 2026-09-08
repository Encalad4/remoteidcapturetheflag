"""
DRIP-Lite Remote ID Viewer - Backend Python
============================================

Faz scan BLE via BlueZ (bleak), filtra pacotes OpenDroneID (UUID 0xFFFA +
AppCode 0x0D), decodifica, valida Authentication Message DRIP-Lite
(HMAC-SHA256 truncado a 17 bytes) e publica o estado dos UAVs num
WebSocket para o viewer web.

Uso:
    pip install bleak aiohttp
    python3 scanner.py

Abre http://localhost:8000 no browser.
"""

import asyncio
import hmac
import hashlib
import json
import struct
import time
import logging
from pathlib import Path

from aiohttp import web, WSMsgType
from bleak import BleakScanner
from bleak.backends.scanner import AdvertisementData
from bleak.backends.device import BLEDevice

# =============================================================================
# CONSTANTES - devem bater com o firmware signer (include/config.h)
# =============================================================================
HMAC_KEY = bytes([
    0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0xBA, 0xBE,
    0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
    0xFE, 0xED, 0xFA, 0xCE, 0xDE, 0xAD, 0xC0, 0xDE,
    0xB0, 0x0B, 0x1E, 0x5F, 0xA1, 0xB2, 0xC3, 0xD4
])

ODID_SERVICE_UUID_16 = 0xFFFA
# BlueZ entrega service_data com a chave no formato canonico de 128 bits
ODID_SERVICE_UUID_STR = "0000fffa-0000-1000-8000-00805f9b34fb"

ODID_APP_CODE    = 0x0D
AUTH_HEADER      = 0x22    # MsgType=2, ProtoVer=2
AUTH_TYPE_HMAC   = 0x0A    # DRIP-Lite
DRIP_MAC_LEN     = 17

FRESHNESS_WINDOW_S = 120   # +/- 120s tolerancia no skew do timestamp
AUTH_TIMEOUT_MS    = 3500  # sem Auth por >3.5s -> volta a PLAIN_RID
UAV_TIMEOUT_MS     = 10000 # sem nada por >10s  -> remove card

HTTP_PORT = 8000

# =============================================================================
logging.basicConfig(level=logging.INFO,
                    format="%(asctime)s %(levelname).1s  %(message)s",
                    datefmt="%H:%M:%S")
log = logging.getLogger("drip")


# =============================================================================
# DECODERS
# =============================================================================
def decode_basic_id(m25: bytes):
    ua_type = m25[1] & 0x0F
    uas_id = m25[2:22].split(b'\x00', 1)[0].decode('ascii', errors='replace')
    return {"uas_id": uas_id, "ua_type": ua_type}


def decode_location(m25: bytes):
    # Layout F3411-19 do Location message
    lat = struct.unpack_from("<i", m25, 8)[0]  * 1e-7
    lon = struct.unpack_from("<i", m25, 12)[0] * 1e-7
    alt_baro = struct.unpack_from("<H", m25, 16)[0] * 0.5 - 1000.0
    alt_geo  = struct.unpack_from("<H", m25, 18)[0] * 0.5 - 1000.0
    return {"lat": lat, "lon": lon, "alt_baro": alt_baro, "alt_geo": alt_geo}


def decode_operator(m25: bytes):
    op_id = m25[2:22].split(b'\x00', 1)[0].decode('ascii', errors='replace')
    return {"op_id": op_id}


def decode_auth(m25: bytes):
    """DRIP-Lite Auth Message:
       byte 0    : 0x22 header
       byte 1    : 0x0A auth type
       bytes 2-5 : u32 LE timestamp (segundos desde 2019-01-01)
       bytes 6-7 : u16 LE counter do Location assinado
       bytes 8-24: 17 bytes de HMAC-SHA256 truncado
    """
    if m25[0] != AUTH_HEADER or m25[1] != AUTH_TYPE_HMAC:
        return None
    ts      = struct.unpack_from("<I", m25, 2)[0]
    counter = struct.unpack_from("<H", m25, 6)[0]
    mac     = bytes(m25[8:8 + DRIP_MAC_LEN])
    return {"ts": ts, "counter": counter, "mac": mac}


def parse_odid(service_data: bytes):
    """Payload ja sem o UUID 16-bit:
         [AppCode=0x0D][msg_counter][25 bytes ODID msg]
    """
    if len(service_data) < 27:
        return None
    if service_data[0] != ODID_APP_CODE:
        return None
    counter = service_data[1]
    msg25   = bytes(service_data[2:27])
    msg_type = (msg25[0] & 0xF0) >> 4
    return {"counter": counter, "msg_type": msg_type, "msg25": msg25}


# =============================================================================
# STATE - UAVs vistos
# =============================================================================
class UavRecord:
    __slots__ = (
        "mac", "first_seen", "last_seen", "rssi",
        "uas_id", "ua_type", "op_id", "loc",
        "last_loc_counter", "last_loc_raw", "last_loc_arrive_ms",
        "last_auth", "last_auth_arrive_ms",
        "trust", "trust_reason",
        "n_packets", "n_loc", "n_auth",
    )

    def __init__(self, mac, rssi):
        self.mac = mac
        self.first_seen = time.time()
        self.last_seen  = time.time()
        self.rssi = rssi

        self.uas_id = None
        self.ua_type = None
        self.op_id = None
        self.loc = None

        self.last_loc_counter   = None
        self.last_loc_raw       = None
        self.last_loc_arrive_ms = 0

        self.last_auth           = None   # dict decoded
        self.last_auth_arrive_ms = 0

        self.trust = "PLAIN_RID"
        self.trust_reason = ""

        self.n_packets = 0
        self.n_loc = 0
        self.n_auth = 0

    def to_dict(self):
        d = {
            "mac":         self.mac,
            "firstSeen":   self.first_seen,
            "lastSeen":    self.last_seen,
            "rssi":        self.rssi,
            "uasId":       self.uas_id,
            "uaType":      self.ua_type,
            "opId":        self.op_id,
            "loc":         self.loc,
            "trust":       self.trust,
            "trustReason": self.trust_reason,
            "nPackets":    self.n_packets,
            "nLoc":        self.n_loc,
            "nAuth":       self.n_auth,
            "lastAuth":    None,
        }
        if self.last_auth:
            d["lastAuth"] = {
                "ts":      self.last_auth["ts"],
                "counter": self.last_auth["counter"],
                "macHex":  self.last_auth["mac"].hex(),
            }
        return d


UAVS: dict[str, UavRecord] = {}

# Referencia para validacao de frescor (igual a logica que usavamos no JS).
# O ESP sem RTC usa millis + offset fixo, entao comparamos skew relativo.
_ref_drip_ts = None
_ref_local_ms = None


def check_freshness(ts):
    global _ref_drip_ts, _ref_local_ms
    now_ms = time.monotonic() * 1000
    if _ref_drip_ts is None:
        _ref_drip_ts = ts
        _ref_local_ms = now_ms
        return True, 0
    local_elapsed = (now_ms - _ref_local_ms) / 1000.0
    uav_elapsed   = ts - _ref_drip_ts
    skew = abs(uav_elapsed - local_elapsed)
    return (skew < FRESHNESS_WINDOW_S), int(skew)


def validate_auth(u: UavRecord):
    if not u.last_auth or u.last_loc_raw is None:
        return

    # O HMAC e calculado sobre: ts(4) || counter(2) || location_raw(25)
    # onde counter vem do proprio Auth Message (e o loc_counter que o
    # firmware usou na hora de assinar). Usamos o Location raw do ultimo
    # Location recebido - se o AUTH chega dentro do mesmo ciclo de 500 ms,
    # eh esse mesmo.
    ts      = u.last_auth["ts"]
    counter = u.last_auth["counter"]

    msg = struct.pack("<IH", ts, counter) + u.last_loc_raw
    full_mac = hmac.new(HMAC_KEY, msg, hashlib.sha256).digest()

    valid = hmac.compare_digest(full_mac[:DRIP_MAC_LEN], u.last_auth["mac"])
    if not valid:
        u.trust = "FORGED"
        u.trust_reason = "invalid HMAC"
        return

    fresh, skew = check_freshness(ts)
    if not fresh:
        u.trust = "REPLAYED"
        u.trust_reason = f"timestamp out of freshness window ({skew}s skew)"
        return

    u.trust = "TRUSTED"
    u.trust_reason = "valid HMAC + fresh timestamp"


def handle_odid_message(u: UavRecord, counter: int, msg25: bytes):
    msg_type = (msg25[0] & 0xF0) >> 4

    if msg_type == 0x0:       # Basic ID
        d = decode_basic_id(msg25)
        u.uas_id = d["uas_id"]
        u.ua_type = d["ua_type"]

    elif msg_type == 0x1:     # Location
        u.loc = decode_location(msg25)
        u.last_loc_counter = counter
        u.last_loc_raw = msg25
        u.last_loc_arrive_ms = time.monotonic() * 1000
        u.n_loc += 1

    elif msg_type == 0x5:     # Operator ID
        d = decode_operator(msg25)
        u.op_id = d["op_id"]

    elif msg_type == 0x2:     # Authentication
        a = decode_auth(msg25)
        if a:
            u.last_auth = a
            u.last_auth_arrive_ms = time.monotonic() * 1000
            u.n_auth += 1
            validate_auth(u)


def update_trust_decay():
    """Se a Auth parou de chegar, rebaixa TRUSTED/REPLAYED para PLAIN_RID.
       Se o UAV sumiu ha mais de UAV_TIMEOUT_MS, remove."""
    now_ms = time.monotonic() * 1000
    now_s  = time.time()
    to_remove = []

    for mac, u in UAVS.items():
        if now_s - u.last_seen > UAV_TIMEOUT_MS / 1000:
            to_remove.append(mac)
            continue
        if u.trust in ("TRUSTED", "REPLAYED"):
            if now_ms - u.last_auth_arrive_ms > AUTH_TIMEOUT_MS:
                u.trust = "PLAIN_RID"
                u.trust_reason = "Auth expired (none for >3.5s)"
    for mac in to_remove:
        del UAVS[mac]


# =============================================================================
# BLE scanner callback
# =============================================================================
def on_advertisement(device: BLEDevice, adv: AdvertisementData):
    # bleak entrega service_data como dict {uuid_str: bytes}
    sd = adv.service_data.get(ODID_SERVICE_UUID_STR)
    if not sd:
        return

    parsed = parse_odid(sd)
    if not parsed:
        return

    mac = device.address.upper()
    u = UAVS.get(mac)
    if not u:
        u = UavRecord(mac, adv.rssi if adv.rssi is not None else -100)
        UAVS[mac] = u
        log.info(f"novo UAV: {mac}")
    else:
        u.rssi = adv.rssi if adv.rssi is not None else u.rssi
        u.last_seen = time.time()

    u.n_packets += 1
    handle_odid_message(u, parsed["counter"], parsed["msg25"])


# =============================================================================
# WebSocket - empurra estado a cada 500ms
# =============================================================================
CLIENTS: set[web.WebSocketResponse] = set()


async def ws_broadcaster():
    """Tarefa em background: a cada 500 ms, envia snapshot do estado."""
    while True:
        await asyncio.sleep(0.5)
        update_trust_decay()
        snapshot = {
            "now": time.time(),
            "uavs": [u.to_dict() for u in UAVS.values()],
        }
        payload = json.dumps(snapshot)
        dead = []
        for ws in CLIENTS:
            if ws.closed:
                dead.append(ws); continue
            try:
                await ws.send_str(payload)
            except Exception:
                dead.append(ws)
        for ws in dead:
            CLIENTS.discard(ws)


async def websocket_handler(request):
    ws = web.WebSocketResponse()
    await ws.prepare(request)
    CLIENTS.add(ws)
    log.info(f"WS cliente conectado ({len(CLIENTS)} total)")
    try:
        async for msg in ws:
            if msg.type == WSMsgType.ERROR:
                log.warning(f"WS erro: {ws.exception()}")
                break
            # nao esperamos mensagens do cliente neste projeto
    finally:
        CLIENTS.discard(ws)
        log.info(f"WS cliente desconectou ({len(CLIENTS)} total)")
    return ws


# =============================================================================
# HTTP estatico
# =============================================================================
WEB_DIR = Path(__file__).parent / "web"


async def index_handler(request):
    return web.FileResponse(WEB_DIR / "index.html")


# =============================================================================
# MAIN
# =============================================================================
async def main():
    # Aplicacao web
    app = web.Application()
    app.router.add_get("/",     index_handler)
    app.router.add_get("/ws",   websocket_handler)
    app.router.add_static("/", str(WEB_DIR))   # viewer.js e qualquer estatico

    runner = web.AppRunner(app)
    await runner.setup()
    site = web.TCPSite(runner, "localhost", HTTP_PORT)
    await site.start()
    log.info(f"HTTP/WS ouvindo em http://localhost:{HTTP_PORT}")

    # BLE scanner
    scanner = BleakScanner(
        detection_callback=on_advertisement,
        # NOTA: nao filtramos por service_uuids porque o filtro BlueZ eh
        # inconsistente. Filtramos manualmente no callback pela presenca
        # de service_data em 0xFFFA.
    )
    await scanner.start()
    log.info("BLE scan iniciado (Ctrl+C para parar)")

    # Broadcaster em paralelo
    broadcaster = asyncio.create_task(ws_broadcaster())

    # Vive
    try:
        while True:
            await asyncio.sleep(3600)
    except (KeyboardInterrupt, asyncio.CancelledError):
        pass
    finally:
        broadcaster.cancel()
        await scanner.stop()
        await runner.cleanup()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        log.info("parando...")
