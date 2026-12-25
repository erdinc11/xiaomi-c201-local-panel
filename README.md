<div align="center">
  <img src="assets/images/banner.png" alt="Xiaomi C201 Local Camera Panel" width="100%">

  <h1>Xiaomi C201 · Local Camera Panel</h1>

  <p><strong>Cloud-free, account-free and fully local camera panel.</strong><br>
  1080p live view, responsive PTZ, night vision, IR lamp, Wi-Fi setup AP and voice announcements in one web interface.</p>

  <p>
    <img alt="100% Local" src="https://img.shields.io/badge/100%25-Local-171717?style=flat-square">
    <img alt="C201" src="https://img.shields.io/badge/Xiaomi-C201-171717?style=flat-square">
    <img alt="1080p JPEG" src="https://img.shields.io/badge/1080p-JPEG-171717?style=flat-square">
    <img alt="MIT License" src="https://img.shields.io/badge/License-MIT-171717?style=flat-square">
  </p>
</div>

---

## Why this project?

The Xiaomi Smart Camera C201 ships as an account-bound, cloud-connected camera. This project turns it into an **independent local camera that runs on its own hardware**: the camera joins your Wi-Fi, serves its own web panel and keeps all video and control traffic on your local network. The goal is to keep older hardware useful without a cloud account and prevent it from becoming e-waste.

- **One binary on the camera:** `c201web` (C, static ARM) handles HTTP, camera capture, PTZ, lamp, Wi-Fi and announcements.
- **No external server:** no go2rtc, cloud bridge, account or internet connection is required.
- **No SD card required:** firmware updates use UART + U-Boot.
- **Reset-safe:** Wi-Fi settings live in `/mnt/data`; the setup AP passphrase is stored in the firmware image.

> **Target hardware:** Xiaomi Smart Camera C201 · `C201-MAIN-01A-2` / `028005031` · SigmaStar SSC372 · SC2336P sensor · ATBM6062 Wi-Fi. Do not try this on other camera revisions.

> **Documentation languages:** The project, firmware UI, comments, documentation and visuals are entirely in English. Turkish documentation is available on the [`tr` branch](https://github.com/erdinc11/xiaomi-c201-local-panel/tree/tr).

---

## Features

| | |
|---|---|
| **Live view** | On-camera JPEG stream: 1080p (1920×1080), 720p, 540p, 360p. Fetch loop with no extra streaming server. |
| **PTZ control** | Four directions, 200 ms refresh while held, instant stop on release. Keyboard arrows and touch support. Overclock speed levels. |
| **Night vision** | Day / Night / Auto; Auto switches with AE-based hysteresis and a cooldown. |
| **IR night light** | On/off through GPIO60; synced with night mode and persistent on the device. |
| **Wi-Fi setup** | `c201-wifi` setup AP (`192.168.1.1`), network scan, WPA2 connection and automatic STA switch. |
| **Physical reset** | Press the device button 15 times with gaps under 2 seconds → saved network is deleted and the camera returns to the setup AP. |
| **Voice announcements** | Speaks setup/address prompts in the setup AP and the camera IP address on the first online connection; includes a mute button. |
| **Audio monitor** | Optional microphone stream played through Web Audio at 16 kHz PCM. |
| **Snapshot & fullscreen** | Downloads the latest frame; fullscreen viewer. |
| **Modern UI** | Neutral gray palette based on `#171717`, two screens that fit desktop 100dvh without scrolling, responsive mobile layout. |
| **Lightweight management** | JSON state and controls for resolution, night mode, lamp, speed and announcements. |

---

## Screenshots

| Desktop — Day | Night vision + IR lamp |
|:---:|:---:|
| ![Desktop panel](assets/images/panel-desktop.png) | ![Night mode](assets/images/panel-night.png) |

| Wi-Fi setup screen | Mobile view | Mobile setup |
|:---:|:---:|:---:|
| ![Setup screen](assets/images/panel-setup.png) | ![Mobile panel](assets/images/panel-mobile.png) | ![Mobile setup](assets/images/panel-setup-mobile.png) |

> The camera scene in the screenshots is a privacy-friendly illustration; it contains no real camera footage.

---

## Animated demos

### PTZ — hold to move, release to stop

![PTZ demo](assets/gifs/ptz-demo.gif)

### Night / day / auto + IR lamp

![Mode and lamp demo](assets/gifs/modes-demo.gif)

### Wi-Fi setup

![Wi-Fi setup demo](assets/gifs/setup-demo.gif)

---

## System architecture

![System architecture](assets/diagrams/architecture.png)

```text
Phone / browser
       │  HTTP (:80, local network only)
       ▼
┌───────────────────────────────┐
│  Xiaomi C201                  │
│  c201web  ── HTTP + JPEG + API│
│  c201net  ── wpa_supplicant   │
│  /bin/motor ── PTZ + IR filter│
│  libdevice_hal ── sensor/ISP  │
└───────────────────────────────┘
```

---

## Quick start

### 1. Connect the camera to your network

On boot the camera tries its saved 2.4 GHz network. If it cannot connect, it scans nearby networks and starts the `c201-wifi` setup AP.

1. Connect your phone to `c201-wifi`. The passphrase is the value you put in `src/ap.conf` when building the image; the example file in this repository does not contain a real passphrase.
2. If your phone warns that there is no internet, choose **Stay connected**.
3. Open `http://192.168.1.1/` in the browser.
4. Pick your network or type its name, enter the Wi-Fi password and press **Connect**.
5. On success the camera saves the network in `/mnt/data/c201.net`. Find the camera's IP address on your router (e.g. `192.168.1.6`) and open `http://CAMERA_IP/` from a device on the same network.

The **Mute voice** button on the setup screen silences the setup announcements.

### 2. Reset Wi-Fi (15 presses)

Press the device button (GPIO44) **15 times** with less than 2 seconds between presses. The camera deletes `/mnt/data/c201.net`, reboots and returns to the `c201-wifi` setup AP. The reset marker is cleared after a successful setup.

### 3. Use the panel

| Control | How it works |
|---|---|
| Direction | Hold one of the four direction buttons or use the arrow keys (`← ↑ → ↓`). It stops immediately on release. |
| Photo | **Take photo** downloads the latest JPEG frame. |
| Fullscreen | Button at the bottom right; press `Esc` to leave. |
| Sound | **Sound off/on** starts or stops the microphone stream. |
| Night vision | **Auto / Day / Night** buttons. |
| Night light | **Night light** button toggles the IR LED (GPIO60). |
| Resolution | Changing the selection restarts the camera; the value is persisted after 5 frames and falls back on failure. |
| Connection | `/state` is polled every 3 seconds; if the stream drops the panel switches back to waiting automatically. |

---

## UART connection and pinout

Firmware installation needs a 3.3V USB-TTL adapter connected to three UART pads on the back of the board. **Do not connect VCC**; power the camera with its own adapter.

![UART pinout](assets/diagrams/uart-pinout.png)

| Board back pad (top to bottom) | USB-TTL adapter | Note |
|:---:|:---:|:---|
| **GND** (top) | GND | Common ground |
| **TX** (middle) | RXD | Data from camera (crossed) |
| **RX** (bottom) | TXD | Data to camera (crossed) |

- Settings: **115200 baud, 8N1, 3.3V TTL**
- The adapter must be set to **3.3V** logic level.
- U-Boot boots with `bootdelay=0`; to catch it, open the serial port, restart the camera and keep sending `Enter`.
- If a PL2303 adapter stalls, rebind the driver:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
# wait 1 second
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

Detailed pinout, U-Boot commands, partition table and SD-less flashing: **[docs/UART.md](docs/UART.md)**

---

## Installation

> Building the source needs a compatible Linux build host, Zig 0.13.0 (`python -m ziglang`), `mksquashfs`, wpa_supplicant 2.11 + libnl-tiny binaries and the camera's base rootfs tree. The base rootfs tree and proprietary camera libraries are not included in this repository.

Step-by-step guide: **[docs/INSTALL.md](docs/INSTALL.md)**

Quick summary:

```sh
# 1) Build the application
cd src
./build-web.sh                         # -> c201web (ARM, static)
HW_DIR=/tmp/c201hw ./build-motor.sh    # -> motor   (uClibc, libdevice_hal)

# 2) Setup AP configuration (choose your own passphrase)
cp ap.conf.example ap.conf && chmod 600 ap.conf

# 3) Optional voice announcement pack (macOS say + ffmpeg)
python3 ../tools/build_voice_pack.py ip.ulaw ../tools/voice.json.example

# 4) Package the ROOTFS image (0x150000 bytes)
BASE_ROOTFS=/tmp/c201fw/rootfs WPA_DIR=~/wpa_supplicant-2.11/wpa_supplicant \
  ../tools/pack-rootfs.sh
```

### SD-less flashing with U-Boot

Catch the `moshontek #` prompt over UART while the camera boots. Classic sequence:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
# only the changed words of the image at 0x22000000 are patched with mw
crc32 0x22000000 0x150000
sf erase 0x50000 0x150000
sf write 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

Helper that automates the proven flow:

```sh
python3 tools/flash_rootfs_uart.py --old old-rootfs.bin --new c201-rootfs.bin \
  --health-url http://192.168.1.6/state
```

The script writes differing words with `mw`, verifies CRCs, erases and writes the partition, reads it back and resets the camera. See **[docs/UART.md](docs/UART.md)** for the full command reference and SD-card alternative.

---

## HTTP API

All endpoints are on port `:80` on the camera. `POST` requests must include the `X-C201: 1` header; responses are `OK` or `NO`. The web panel uses the same API.

| Method | Path | Body / query | Description |
|:---:|---|---|---|
| GET | `/` | — | Panel HTML (setup screen while in setup mode) |
| GET | `/state` | — | JSON state |
| GET | `/frame.jpg` | — | Latest JPEG frame (`503` if older than 3 s) |
| GET | `/audio?start=N` | sample cursor | 4-byte LE cursor + 16 kHz mono PCM (s16le) |
| GET | `/networks` | — | Network scan results in setup mode |
| POST | `/ptz` | `0..3` + optional speed; `S` | Direction: 0 right, 1 left, 2 up, 3 down; `S` stop |
| POST | `/speed` | single character | Saves default PTZ speed (`0..7`, `a..h`) |
| POST | `/mode` | `0` / `1` / `2` | Day / Night / Auto; updates the lamp too |
| POST | `/lamp` | `0` / `1` | Turns the IR night light on/off (GPIO60) |
| POST | `/res` | `360`, `540`, `720`, `1080` | Changes resolution and restarts the camera |
| POST | `/join` | `ssid\npassword` | Setup mode only: attempts Wi-Fi connection |
| POST | `/mute` | `1` / `0` | Setup mode only: mutes/unmutes announcements |

Example `/state`:

```json
{
  "setup": 0, "bad": 0, "mute": 0, "h": 1080,
  "mode": 2, "night": 0, "lamp": 0,
  "mic": 1, "motor": 1, "samples": 1000, "frames": 100,
  "ao": 0, "iq": 38, "iqFail": 0,
  "g60": 0, "g80": 1, "g81": 0, "btn": 1, "bn": 0
}
```

Full field descriptions, status codes and `curl` examples: **[docs/API.md](docs/API.md)**

---

## PTZ speeds and technical notes

- The second character of the `POST /ptz` body is the speed selector: `0..7` built-in speeds and `a..h` overclock levels. The default speed is stored in `/mnt/data/c201.ptzspeed`.
- The highest built-in speed is `7`; the fastest reliable overclock level was measured as **`d`** (C=100, base speed 6). Levels `e..h` did not move the motor in testing.
- The motor driver sleeps after `hal_motor_stop`, so `hal_motor_speed_set` is called again at the start of each movement.
- The motor helper stops automatically if no command arrives for 500 ms; the panel refreshes the command every 200 ms while a direction is held.
- Control requests run in separate threads; `TCP_NODELAY` is enabled and typical response time is 15–40 ms.
- Reaching a mechanical stop can leave the image dark or empty; avoid long presses. If needed, `/res` restarts the motor driver.

Measurement tool: `C201_URL=http://192.168.1.6 python3 tools/measure_speed.py d 7`

---

## Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| Panel does not open | The camera may be in setup AP mode; connect to `c201-wifi` and open `http://192.168.1.1/`, or find its current IP on the router. |
| No networks during setup | The camera scans 2.4 GHz networks; 5 GHz networks are not listed. You can type the SSID manually. |
| Wi-Fi connection fails | Make sure the password is 8–63 bytes (leave empty for open networks). After a failure the setup AP returns. |
| Black/dark image | PTZ may be at a mechanical stop; reboot with `/res` or move in the opposite direction. |
| IR lamp does not light | If `g60=1` is reported, the front LED/IR board connector or flex cable may be loose; inspect the connector. |
| Status LED does not light | GPIO80=1 / GPIO81=0 are driven by software; the same connector/flex issue may apply. |
| U-Boot prompt not caught | Open the serial port and send `Enter` continuously while power-cycling; rebind the PL2303 driver if needed. |
| No voice announcements | A missing or corrupt `/etc/ip.ulaw` silently disables announcements; generate and package the pack with `tools/build_voice_pack.py`. |
| `motor` not connected | `/bin/motor` or `libdevice_hal` may be missing; `/state` will show `motor:0`. |

More: **[docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)**

---

## Project layout

```text
.
├── assets/
│   ├── diagrams/          # UART pinout, architecture diagram (SVG + PNG)
│   ├── gifs/              # PTZ, modes, Wi-Fi setup demos
│   └── images/            # Banner, screenshots
├── docs/
│   ├── API.md             # HTTP API reference
│   ├── INSTALL.md         # Build, packaging, Wi-Fi setup
│   ├── USAGE.md           # Panel usage and behavior
│   ├── TROUBLESHOOTING.md # Common issues
│   └── UART.md            # Pinout, U-Boot, SD-less firmware updates
├── src/
│   ├── web.c              # HTTP server, camera, PTZ, lamp, audio, Wi-Fi
│   ├── motor.c            # PTZ + IR filter helper
│   ├── panel.src.html     # Editable UI source
│   ├── panel.html         # Compact HTML installed on the camera
│   ├── net.sh             # Wi-Fi setup / STA manager (c201net)
│   ├── start.sh           # Boot script
│   ├── dhcp.sh, pool      # Setup AP DHCP settings
│   ├── ap.conf.example    # Setup AP example (change the passphrase)
│   ├── mi.c, mi.h, iq_groups.h  # openlens-fw based camera layer
│   └── build-*.sh         # Zig build scripts
├── third_party/openlens-fw/  # MIT license and source notice
├── tools/
│   ├── pack-rootfs.sh     # squashfs ROOTFS packager
│   ├── flash_rootfs_uart.py  # U-Boot + UART patch/flash helper
│   ├── build_voice_pack.py   # ip.ulaw voice pack generator
│   ├── measure_speed.py      # PTZ speed measurement
│   └── voice.json.example    # Voice announcement example texts
├── .gitignore
├── LICENSE
└── README.md
```

---

## Security, limits and legal notes

- This project is **local maintenance and repair for your own device only**. The camera serves an unencrypted HTTP panel without authentication; keep it on a trusted local network and never expose it to the internet or shared networks.
- No internet connection, Xiaomi account, cloud or mobile app is used at runtime. Personal Wi-Fi credentials and device keys are not included in this repository; keep your own values separate.
- Flashing firmware is risky: a wrong image or wrong camera model can cause permanent damage. Take a full SPI flash backup before flashing.
- This repository contains no real setup AP passphrase, voice recording or device key; `ap.conf.example` is only an example.
- The camera scene in the visuals is an illustration; screenshots contain no personal camera footage.
- Third-party components on the camera originate from `openlens-fw` (MIT); see `third_party/openlens-fw/`. This project is released under the MIT license.

---

## Documentation

- [Installation and build](docs/INSTALL.md)
- [Usage guide](docs/USAGE.md)
- [HTTP API reference](docs/API.md)
- [UART, U-Boot and firmware flashing](docs/UART.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Turkish documentation (`tr` branch)](https://github.com/erdinc11/xiaomi-c201-local-panel/tree/tr)

## Credits

- Local camera layer and low-level helpers are based on [mlaify/openlens-fw](https://github.com/mlaify/openlens-fw) (MIT).
- Panel, motor helper, Wi-Fi setup flow, voice engine, docs and visuals were developed for this project.
