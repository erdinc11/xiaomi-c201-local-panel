# Installation and build

This guide explains how to build the project from source and install it on the Xiaomi Smart Camera C201. Target hardware: **Xiaomi Smart Camera C201**, board `C201-MAIN-01A-2` / `028005031`, SC2336P sensor, 16 MB SPI flash.

> **Responsibility:** This is local maintenance/repair work on your own device. It is not guaranteed to work on other models or firmware revisions. Take a full flash backup before flashing.

## 1. Components

| Component | Source | Location on camera |
|---|---|---|
| HTTP panel + camera + audio + Wi-Fi API | `src/web.c`, `src/mi.c`, `src/iq_groups.h` | `/bin/c201web` |
| PTZ / IR filter helper | `src/motor.c` | `/bin/motor` |
| Interface | `src/panel.html` (source: `panel.src.html`) | `/etc/panel.html` |
| Wi-Fi manager | `src/net.sh` | `/bin/c201net` |
| Startup script | `src/start.sh` (appended to rcS) | `/etc/init.d/rcS` |
| Setup AP config | `src/ap.conf` | `/etc/c201-ap` |
| Setup DHCP | `src/dhcp.sh`, `src/pool` | `/etc/c201-dhcp`, `/etc/c201-pool` |
| wpa_supplicant / wpa_cli | wpa_supplicant 2.11 | `/usr/bin/` |
| Voice announcement pack (optional) | `tools/build_voice_pack.py` | `/etc/ip.ulaw` |
| Camera layer | [openlens-fw](https://github.com/mlaify/openlens-fw) (MIT) | compiled into `mi.c` |

`mi.c`, `mi.h` and `iq_groups.h` are adapted from the openlens-fw project. The remaining files belong to this project.

## 2. Requirements

### Build host

- Linux x86_64 (or a compatible cross-build environment)
- Python 3 and the **Zig 0.13.0** Python package: `python3 -m pip install ziglang==0.13.0`
  - `arm-linux-musleabihf` target for `c201web`
  - `arm-linux-gnueabihf` object output for `motor`
- `arm-linux-gnueabihf-ld` (for linking the motor helper)
- `squashfs-tools` (`mksquashfs`, `unsquashfs`)
- `wpa_supplicant 2.11` sources and `libnl-tiny` (static ARM build)
- `pyserial`: `python3 -m pip install pyserial`
- 3.3V USB-TTL adapter (PL2303, CH340, etc.)

### Files not included in the repository

The following files are not included because of licensing or device-specific data; provide them from your own camera/environment:

1. **Base rootfs tree** (`BASE_ROOTFS`, e.g. `/tmp/c201fw/rootfs`): a directory extracted from a compatible C201 ROOTFS image with `unsquashfs`. It must contain directories such as `/bin`, `/etc`, `/usr`, `/mnt/usr` and files `/etc/init.d/rcS`, `/etc/inittab`.
2. **Original camera libraries** (`libdevice_hal.so`, `libc.so.0`): used to link `motor`. They can be extracted from the original rootfs; pass the directory with `HW_DIR`.
3. **wpa_supplicant 2.11 + libnl-tiny static binaries**: pass their directory with `WPA_DIR`.
4. **Setup AP passphrase**: you create `src/ap.conf`; no real passphrase is stored in the repository.
5. **Voice pack** (`src/ip.ulaw`): optional; generate it with your own texts.

## 3. Build the application

### 3.1 c201web

```sh
cd src
./build-web.sh
```

The script runs:

```sh
python -m ziglang cc -target arm-linux-musleabihf -mcpu=cortex_a7 -Oz -static -s \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  web.c mi.c -lm -pthread -o c201web
```

Output: static ARM ELF `src/c201web` (about 95 KB). At runtime it resolves `libdevice_hal` symbols against the camera's existing library.

### 3.2 motor helper

`motor` controls the PTZ motor driver and the IR filter actuator. It links against the camera's `/lib/ld-uClibc.so.0`, `libdevice_hal.so.0` and `libc.so.0`.

```sh
HW_DIR=/tmp/c201hw ./build-motor.sh
```

`HW_DIR` must contain `libdevice_hal.so` and `libc.so.0`. `arm-linux-gnueabihf-ld` is the ARM linker from your Linux distribution's `binutils-arm-linux-gnueabihf` package.

## 4. Configuration

### 4.1 Setup AP (`src/ap.conf`)

```sh
cp src/ap.conf.example src/ap.conf
chmod 600 src/ap.conf
```

Example file:

```ini
ctrl_interface=/var/run/wpa_supplicant
network={
 ssid="c201-wifi"
 mode=2
 frequency=2437
 proto=RSN
 key_mgmt=WPA-PSK
 pairwise=CCMP
 psk="change-me-1234"
}
```

- Replace `psk` with **your own strong passphrase** (8–63 ASCII characters; do not use quotes or newlines).
- `frequency=2437` is 2.4 GHz channel 6; change it if needed.
- The file is installed as `/etc/c201-ap` with mode 600 and is used on every boot and 15-press reset.
- `ap.conf` is covered by `.gitignore`; never commit your real passphrase.

### 4.2 Voice announcement pack (optional)

`web.c` silently disables announcements when `/etc/ip.ulaw` is missing. The pack contains 13 clips in a fixed 33,859-byte `C2AU` container:

| Clip | Content | When it plays |
|---:|---|---|
| 0 | Short setup announcement | Setup AP with no connected client, every 15 s |
| 1 | Address sentence (e.g. "Address one ninety-two...") | Setup AP with a connected phone, every 15 s |
| 2 | "Address" | Before the IP address on the first online connection |
| 3–12 | "zero", "one", ..., "nine" | IP address digits |

On macOS with `say` and `ffmpeg`, generate your own pack:

```sh
python3 tools/build_voice_pack.py src/ip.ulaw tools/voice.json.example
```

For custom texts, copy `tools/voice.json.example` and edit it. `voice` is an installed macOS voice (for example `Daniel`), and `rate` is the speech rate. If the total exceeds the 33,859-byte budget, the script fails; shorten the texts or increase `rate`. The generated `src/ip.ulaw` is covered by `.gitignore`.

### 4.3 Interface HTML

- `src/panel.src.html` is the editable source.
- `src/panel.html` is the served, compact version installed on the camera.
- After editing the source, the simplest option is `cp src/panel.src.html src/panel.html`; `web.c` serves the file up to 64 KB and the source is below that limit. You can also strip whitespace/newlines to reduce the size.
- The interface is in English and uses the `#171717` neutral gray palette.

## 5. wpa_supplicant binaries

The camera needs `/usr/bin/wpa_supplicant` and `/usr/bin/wpa_cli`. Build them statically from wpa_supplicant 2.11 sources with `libnl-tiny`:

- Target: `arm-linux-musleabihf`, `cortex_a7`, `-Os -static`
- `.config`: `CONFIG_DRIVER_NL80211=y`, `CONFIG_LIBNL_TINY=y`, `CONFIG_AP=y`, `CONFIG_CTRL_IFACE=y`, `CONFIG_BACKEND=file`, `CONFIG_TLS=internal`, `CONFIG_INTERNAL_LIBTOMMATH=y`, `CONFIG_CRYPTO=internal`, `CONFIG_NO_RADIUS=y`, `CONFIG_NO_ACCOUNTING=y`, `CONFIG_NO_STDOUT_DEBUG=y`, `CONFIG_NO_ROAMING=y`, `CONFIG_NO_TKIP=y`
- Build `wpa_supplicant` and `wpa_cli`; `pack-rootfs.sh` collects them from `WPA_DIR`.

## 6. Package the ROOTFS image

```sh
BASE_ROOTFS=/tmp/c201fw/rootfs \
WPA_DIR=$HOME/wpa_supplicant-2.11/wpa_supplicant \
OUT_IMG=$PWD/c201-rootfs.bin \
./tools/pack-rootfs.sh
```

What the script does:

1. Copies `BASE_ROOTFS` into a temporary directory.
2. Installs `c201web`, `motor`, `net.sh` (→ `c201net`), `panel.html`, `ap.conf` (→ `/etc/c201-ap`), `pool`, `dhcp.sh`, `wpa_supplicant`, `wpa_cli`.
3. Adds `ip.ulaw` as `/etc/ip.ulaw` when present; otherwise announcements stay disabled.
4. Removes everything after `# Start all init scripts` in `rcS` and appends the contents of `start.sh`; removes the `ttyS0::respawn:` line from `inittab`.
5. Builds the image with `mksquashfs -comp xz -b 131072`, pads it to 1,376,256 bytes and checks the size and readback.
6. Writes `c201-rootfs.bin` and prints its SHA256.

The output must be exactly **1,376,256 bytes** (`0x150000`). If it is larger, remove unnecessary files from the base tree (Bluetooth tools are already excluded from the package).

## 7. Install on the camera

Installation uses UART + U-Boot. See **[UART.md](UART.md)** for the pinout, commands and SD-card alternative.

Quick flow:

```sh
python3 tools/flash_rootfs_uart.py \
  --old old-rootfs.bin --new c201-rootfs.bin \
  --port /dev/ttyUSB0 --health-url http://192.168.1.6/state
```

Start the script, then put the camera into a power cycle. The script verifies CRCs before writing and aborts if the existing flash content does not match `--old`.

## 8. First boot and Wi-Fi setup

1. The camera boots. If there is no saved network (`/mnt/data/c201.net`) or the connection fails, it scans and starts the `c201-wifi` AP (`192.168.1.1`).
2. Connect your phone to `c201-wifi` using the passphrase from `ap.conf`.
3. If your phone warns about no internet, choose **Stay connected**.
4. Open `http://192.168.1.1/`. Nearby 2.4 GHz networks are listed; pick yours or enter the SSID manually, enter the password and press **Connect**.
5. The camera tries the connection. On success it writes `/mnt/data/c201.net` and removes `/tmp/setup`. On failure it starts `c201-wifi` again and the panel shows "Connection failed...".
6. From a device on your home network, open the IP address assigned to the camera: `http://CAMERA_IP/`.

The panel is unencrypted HTTP without a password; use it only on a trusted local network. While in setup mode, live view and control endpoints are disabled; only setup endpoints (`/`, `/networks`, `/join`, `/mute`, `/state`) work.

## 9. Verify the installation

```sh
curl -s http://CAMERA_IP/state
curl -s http://CAMERA_IP/frame.jpg -o frame.jpg
file frame.jpg
```

Expected:

- `/state` has `"motor":1`, `"setup":0`, `"h":1080` (or your chosen resolution)
- `frames` increases over time
- `frame.jpg` is a valid JPEG
- The panel shows live video, PTZ buttons and mode buttons

If something fails, see **[TROUBLESHOOTING.md](TROUBLESHOOTING.md)**.
