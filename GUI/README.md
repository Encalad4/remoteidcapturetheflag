# Remote ID Capture-the-Flag GUI

This is a separate local web application for the `Clone`, `ghost_atack`, and
`drip` PlatformIO projects. It is designed for a controlled cybersecurity
competition or classroom demonstration.

The GUI does not modify the firmware projects or accept arbitrary commands.
Students answer conceptual questions, and the backend only runs one of the
predefined PlatformIO upload environments after every answer is correct.

## Requirements

- Python 3.9+
- PlatformIO available as `pio` or `platformio` in `PATH`
- Python packages from `requirements.txt`
- An ESP32 connected by USB

## Run

From the repository root:

```bash
cd GUI
python -m venv .venv

# Windows PowerShell
.venv\\Scripts\\Activate.ps1

# macOS/Linux
# source .venv/bin/activate

pip install -r requirements.txt
python server.py
```

Open <http://127.0.0.1:8000>.

The backend detects serial ports periodically. Select the detected ESP32 port,
choose a project and board, answer the questions, and upload only after the
validation panel reports that all answers are correct.

## Upload mapping

The server uses this fixed mapping:

| Project | Board | PlatformIO environment |
|---|---|---|
| Ghost simulator | V1.2 | `rid_sim_v1_2` |
| Ghost simulator | V4 | `rid_sim_v4` |
| Clone | V1.2 | `cloner_v1_2` |
| Clone | V4 | `cloner_v4` |
| DRIP signer | V1.2 | `drip_signer_v1_2` |
| DRIP signer | V4 | `drip_signer_v4` |

The upload command is constructed from this allowlist and is never taken from
the browser.

