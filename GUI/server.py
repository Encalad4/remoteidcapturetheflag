"""Local teaching GUI for the Remote ID Capture-the-Flag repository."""

from __future__ import annotations

import asyncio
import json
import os
import shutil
import subprocess
import sys
import time
import uuid
from pathlib import Path
from typing import Any

from aiohttp import WSMsgType, web

try:
    from serial.tools import list_ports
except ImportError:  # Keep the server importable and show the issue in the UI.
    list_ports = None


ROOT = Path(__file__).resolve().parent.parent
GUI_DIR = Path(__file__).resolve().parent
WEB_DIR = GUI_DIR / "web"


PROJECTS: dict[str, dict[str, Any]] = {
    "ghost": {
        "name": "Ghost simulator",
        "directory": "ghost_atack",
        "description": "Five fictitious UAV identities transmitted through one ESP32.",
        "environments": {"v1_2": "rid_sim_v1_2", "v4": "rid_sim_v4"},
        "questions": [
            {
                "id": "identity_count",
                "label": "How should this project represent UAV identities?",
                "choices": [
                    {"value": "one", "label": "One real UAV identity"},
                    {"value": "many", "label": "Several fictitious UAV identities"},
                    {"value": "key", "label": "One cryptographic key only"},
                ],
                "answer": "many",
                "explanation": "The simulator cycles through five separate fictitious UAV records.",
            },
            {
                "id": "mac_addresses",
                "label": "How should the simulated UAVs be identified at the BLE layer?",
                "choices": [
                    {"value": "distinct", "label": "Each should use a distinct MAC address"},
                    {"value": "same", "label": "All should use the same MAC address"},
                    {"value": "none", "label": "They should not advertise BLE"},
                ],
                "answer": "distinct",
                "explanation": "The firmware changes the static random BLE address for each simulated UAV.",
            },
            {
                "id": "authentication",
                "label": "Should the plain ghost simulator produce valid DRIP authentication?",
                "choices": [
                    {"value": "yes", "label": "Yes, every packet must be authenticated"},
                    {"value": "no", "label": "No, it demonstrates unauthenticated Remote ID"},
                    {"value": "random", "label": "Only when the display is active"},
                ],
                "answer": "no",
                "explanation": "The simulator sends Basic ID, Location, System, and Operator ID messages, but no DRIP authentication message.",
            },
        ],
    },
    "clone": {
        "name": "Clone demonstrator",
        "directory": "Clone",
        "description": "Scans Remote ID, lets the user select a record, and transmits a marked clone.",
        "environments": {"v1_2": "cloner_v1_2", "v4": "cloner_v4"},
        "questions": [
            {
                "id": "source",
                "label": "Where does the clone obtain the identity and location data?",
                "choices": [
                    {"value": "captured", "label": "From a detected Remote ID transmission"},
                    {"value": "gnss", "label": "Only from its own GNSS receiver"},
                    {"value": "cloud", "label": "From an online account"},
                ],
                "answer": "captured",
                "explanation": "The Clone firmware scans BLE and stores Basic ID, Location, Operator ID, and MAC data from a selected UAV.",
            },
            {
                "id": "valid_auth",
                "label": "Can the clone create a valid DRIP authentication message without the legitimate key?",
                "choices": [
                    {"value": "yes", "label": "Yes, copying the packet is enough"},
                    {"value": "no", "label": "No, it lacks the legitimate authentication key"},
                    {"value": "mac", "label": "Yes, if it copies the MAC address"},
                ],
                "answer": "no",
                "explanation": "The clone can copy visible fields, but it cannot reproduce the legitimate HMAC.",
            },
            {
                "id": "auth_packet",
                "label": "What should the clone’s authentication-shaped packet represent in this demo?",
                "choices": [
                    {"value": "valid", "label": "A valid trusted signature"},
                    {"value": "forged", "label": "A forged signature that the viewer marks FORGED"},
                    {"value": "none", "label": "A packet that cannot be detected"},
                ],
                "answer": "forged",
                "explanation": "The repository intentionally sends random authentication bytes so the viewer can demonstrate the FORGED classification.",
            },
            {
                "id": "prefix",
                "label": "Why does the default clone add the CS538- prefix to the UAS ID?",
                "choices": [
                    {"value": "mark", "label": "To make the demonstration clone distinguishable"},
                    {"value": "encrypt", "label": "To encrypt the UAS ID"},
                    {"value": "auth", "label": "To create the HMAC key"},
                ],
                "answer": "mark",
                "explanation": "The prefix is a safety and teaching marker; it does not provide authentication or encryption.",
            },
        ],
    },
    "drip": {
        "name": "DRIP signer",
        "directory": "drip",
        "description": "Transmits one UAV identity with a didactic HMAC-SHA256 authentication message.",
        "environments": {"v1_2": "drip_signer_v1_2", "v4": "drip_signer_v4"},
        "questions": [
            {
                "id": "auth_enabled",
                "label": "Does this firmware transmit an authentication message?",
                "choices": [
                    {"value": "yes", "label": "Yes"},
                    {"value": "no", "label": "No"},
                    {"value": "scan", "label": "Only while scanning"},
                ],
                "answer": "yes",
                "explanation": "The signer uses a five-slot cycle with Basic ID, Location, System, Operator ID, and Authentication.",
            },
            {
                "id": "algorithm",
                "label": "Which mechanism protects the demonstration authentication message?",
                "choices": [
                    {"value": "hmac", "label": "HMAC-SHA256"},
                    {"value": "plain", "label": "A plain-text checksum"},
                    {"value": "mac", "label": "The BLE MAC address alone"},
                ],
                "answer": "hmac",
                "explanation": "The signer and viewer share a didactic HMAC-SHA256 key.",
            },
            {
                "id": "trusted",
                "label": "When does the viewer classify the signer as TRUSTED?",
                "choices": [
                    {"value": "identity", "label": "When the UAS ID looks familiar"},
                    {"value": "valid", "label": "When the HMAC is valid and the timestamp is fresh"},
                    {"value": "strong", "label": "When the BLE signal is strong"},
                ],
                "answer": "valid",
                "explanation": "The viewer requires both a valid HMAC and a fresh timestamp.",
            },
            {
                "id": "production",
                "label": "Is the hardcoded HMAC key a production-grade key-management design?",
                "choices": [
                    {"value": "yes", "label": "Yes"},
                    {"value": "no", "label": "No, it is intentionally didactic"},
                    {"value": "unknown", "label": "It depends on the display"},
                ],
                "answer": "no",
                "explanation": "The repository documents the shared hardcoded key as a teaching simplification, not a production design.",
            },
        ],
    },
}


JOBS: dict[str, dict[str, Any]] = {}
CLIENTS: set[web.WebSocketResponse] = set()


def public_projects() -> dict[str, Any]:
    return {
        key: {
            "name": data["name"],
            "description": data["description"],
            "questions": [
                {k: q[k] for k in ("id", "label", "choices")}
                for q in data["questions"]
            ],
        }
        for key, data in PROJECTS.items()
    }


def serial_devices() -> list[dict[str, Any]]:
    if list_ports is None:
        return []
    devices = []
    for port in list_ports.comports():
        text = " ".join(filter(None, [port.description, port.manufacturer, port.product]))
        devices.append({
            "port": port.device,
            "description": port.description or "Serial device",
            "details": text,
            "likelyEsp32": any(word in text.lower() for word in ("esp32", "cp210", "ch340", "usb serial")),
        })
    return devices


def validate_config(payload: dict[str, Any]) -> tuple[bool, dict[str, Any]]:
    project_key = payload.get("project")
    project = PROJECTS.get(project_key)
    if not project:
        return False, {"error": "Unknown project.", "fields": {}}

    answers = payload.get("answers") or {}
    fields: dict[str, Any] = {}
    all_correct = True
    for question in project["questions"]:
        selected = answers.get(question["id"])
        correct = selected == question["answer"]
        fields[question["id"]] = {
            "correct": correct,
            "selected": selected,
            "message": "Correct." if correct else "Not quite: " + question["explanation"],
            "explanation": question["explanation"] if correct else None,
        }
        all_correct = all_correct and correct
    return all_correct, {"fields": fields, "allCorrect": all_correct}


async def broadcast(event: dict[str, Any]) -> None:
    message = json.dumps(event)
    dead = []
    for ws in CLIENTS:
        try:
            await ws.send_str(message)
        except Exception:
            dead.append(ws)
    for ws in dead:
        CLIENTS.discard(ws)


async def run_upload(job_id: str, project_key: str, board: str, port: str) -> None:
    project = PROJECTS[project_key]
    env_name = project["environments"][board]
    project_dir = ROOT / project["directory"]
    pio = shutil.which("pio") or shutil.which("platformio")
    job = JOBS[job_id]

    if not pio:
        job.update(status="error", message="PlatformIO was not found in PATH.")
        await broadcast({"type": "job", "job": job})
        return

    command = [pio, "run", "-e", env_name, "-t", "upload", "--upload-port", port]
    job.update(status="running", command="pio run -e %s -t upload --upload-port %s" % (env_name, port))
    await broadcast({"type": "job", "job": job})

    try:
        process = await asyncio.create_subprocess_exec(
            *command,
            cwd=str(project_dir),
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT,
        )
        assert process.stdout is not None
        async for raw_line in process.stdout:
            line = raw_line.decode(errors="replace").rstrip()
            job["output"].append(line)
            await broadcast({"type": "job_output", "jobId": job_id, "line": line})
        code = await process.wait()
        job.update(status="success" if code == 0 else "error", exitCode=code)
        job["message"] = "Upload completed." if code == 0 else "PlatformIO upload failed."
    except Exception as exc:
        job.update(status="error", message=f"Could not start upload: {exc}")
    await broadcast({"type": "job", "job": job})


async def api_status(request: web.Request) -> web.Response:
    return web.json_response({"devices": serial_devices(), "jobs": list(JOBS.values())[-5:]})


async def api_projects(request: web.Request) -> web.Response:
    return web.json_response({"projects": public_projects()})


async def api_validate(request: web.Request) -> web.Response:
    payload = await request.json()
    _, result = validate_config(payload)
    return web.json_response(result)


async def api_upload(request: web.Request) -> web.Response:
    if any(job.get("status") == "running" for job in JOBS.values()):
        return web.json_response({"error": "An upload is already running."}, status=409)

    payload = await request.json()
    valid, result = validate_config(payload)
    if not valid:
        return web.json_response({"error": "All configuration answers must be correct.", **result}, status=400)

    project_key = payload.get("project")
    board = payload.get("board")
    port = payload.get("port")
    if project_key not in PROJECTS or board not in PROJECTS[project_key]["environments"]:
        return web.json_response({"error": "Invalid project or board."}, status=400)
    if not port or port not in {device["port"] for device in serial_devices()}:
        return web.json_response({"error": "The selected serial port is not currently detected."}, status=400)

    job_id = uuid.uuid4().hex
    job = {"id": job_id, "status": "queued", "project": project_key, "board": board,
           "port": port, "created": time.time(), "output": []}
    JOBS[job_id] = job
    asyncio.create_task(run_upload(job_id, project_key, board, port))
    return web.json_response({"job": job})


async def api_job(request: web.Request) -> web.Response:
    job = JOBS.get(request.match_info["job_id"])
    if not job:
        raise web.HTTPNotFound()
    return web.json_response({"job": job})


async def websocket(request: web.Request) -> web.WebSocketResponse:
    ws = web.WebSocketResponse()
    await ws.prepare(request)
    CLIENTS.add(ws)
    try:
        async for message in ws:
            if message.type == WSMsgType.ERROR:
                break
    finally:
        CLIENTS.discard(ws)
    return ws


async def index(request: web.Request) -> web.FileResponse:
    return web.FileResponse(WEB_DIR / "index.html")


def create_app() -> web.Application:
    app = web.Application()
    app.router.add_get("/", index)
    app.router.add_get("/api/status", api_status)
    app.router.add_get("/api/projects", api_projects)
    app.router.add_post("/api/validate", api_validate)
    app.router.add_post("/api/upload", api_upload)
    app.router.add_get("/api/jobs/{job_id}", api_job)
    app.router.add_get("/ws", websocket)
    return app


if __name__ == "__main__":
    web.run_app(create_app(), host="127.0.0.1", port=int(os.getenv("GUI_PORT", "8000")))

