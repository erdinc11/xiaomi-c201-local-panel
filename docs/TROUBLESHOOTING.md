# Troubleshooting

This guide lists common problems with their causes and fixes. Checking `/state` first isolates most issues quickly:

```sh
curl -s http://CAMERA_IP/state
```

## Panel / network

### `http://192.168.1.6/` does not open

- The camera may have dropped off the home network and entered **setup AP mode**. Connect your phone to `c201-wifi` and open `http://192.168.1.1/`. If the setup screen appears, the camera is not on your home network.
- If your Wi-Fi password changed or the router assigned a new IP, look for the `c201` hostname or MAC `BC:AD:AE:3D:B3:23` on the router.
- After boot, network scanning and AP/STA transition can take up to 30 seconds. Wait a few seconds and reload.
- If your phone leaves the network because there is no internet, enable **Stay connected / Do not switch automatically** for this network.

### Network list is empty on the setup screen

- Scanning is done on the 2.4 GHz band. If the router only broadcasts 5 GHz, type the SSID manually.
- The scan may still be running right after the page opens; reload.
- If the SSID contains unusual characters, typing it manually may be more reliable than selecting it.

### Wi-Fi does not connect

- The password must be 8–63 bytes (leave it empty for open networks). Check leading/trailing spaces.
- On failure the camera returns to AP mode with `bad` set to `1`; the panel shows "Connection failed...". Reconnect your phone to `c201-wifi` and try again.
- WPA2-PSK is targeted; WPA3-only and enterprise (802.1X) networks are not supported.
- To clear a saved network and start over, press the device button 15 times with 2-second gaps.

### I forgot the setup AP passphrase

The passphrase is in `/etc/c201-ap` in the firmware image; it is the value in your `src/ap.conf`. If you lost it, build a new rootfs image with a new `ap.conf` and flash it over UART. The 15-press reset does not change the passphrase.

## Video and night vision

### Waiting for video / black screen

- Is `frames` increasing in `/state`? If not, `c201web` may not be able to start the camera stream; try another resolution via `/res` (camera restarts) or power-cycle the camera.
- If `frames` increases but the panel shows waiting, check browser cache or network filtering; press **Refresh** or reload the page.
- If PTZ reached a mechanical stop, the image may be dark or corrupted; move in the opposite direction or restart with `/res`.
- If the camera cannot produce a frame within 13 seconds, it falls back to 360p from the trial or saved resolution; this is expected behavior.

### Night mode does not switch

- Make sure the mode is **Auto** (`mode=2`). Auto reads AE data every 500 ms; the threshold must be crossed 8 times in a row and at least 20 seconds must pass since the last transition.
- After boot one full day/night cycle runs to settle the sensor; the first 16 seconds may look unstable.
- **Day** and **Night** buttons lock the mode manually; automatic switching does not happen even if lighting changes.

### IR night light or status LED does not light

- Check `lamp`, `g60`, `g80` and `g81` in `/state`. With the lamp on, `lamp:1` and `g60:1` are expected; status LED uses `g80:1`, `g81:0`.
- If the software values are correct but no light appears, the **front LED/IR board connector or flex cable** may be loose or disconnected after opening the device. This is a hardware connection issue; power off and inspect the cable.
- The lamp turns on automatically in Night mode and off in Day mode. Manual `POST /lamp` lasts until the next mode change.

## PTZ / motor

### Direction button does nothing

- If `motor:0` appears in `/state`, `/bin/motor` is not running or `libdevice_hal` failed to load. Check that the image was packaged correctly and `/bin/motor` is executable.
- If `/ptz` returns `NO`, motor acknowledgement (`Y`) may be missing; try restarting the camera.
- The camera may be at a mechanical stop; move in the opposite direction or restart with `/res`.

### Movement is too slow or too fast

- The default speed is in `/mnt/data/c201.ptzspeed`. The installed default `d` is a fast overclock level; to slow down, send a built-in level such as `7` or `6` via `POST /speed`.
- The motor does not move at `e..h`; `d` is the fastest reliable level.
- A single `POST /ptz` command stops after 500 ms for safety; continuous movement comes from the panel's 200 ms refresh.

## Audio

### No microphone audio

- Press the **Sound** button in the panel; browsers require a user click before playing audio.
- If `mic:0` appears in `/state`, microphone capture did not start; the camera may have failed to open the audio hardware.
- Audio closes when the tab is hidden; return and enable it again.

### No voice announcements

- Is `/etc/ip.ulaw` present in the image? Without it `web.c` silently skips announcements. Generate a pack with `tools/build_voice_pack.py` and package it with `tools/pack-rootfs.sh`.
- **Mute voice** may still be enabled on the setup screen (`mute:1`); unmute it.
- Announcements play at 15-second intervals; do not expect immediate audio.
- On an online connection the IP announcement plays only 3 times on the first connection.

## UART / firmware flashing

### U-Boot prompt is not caught

- Because `bootdelay=0`, Enter must arrive before boot proceeds. Open the serial port before powering the camera and keep sending `\r`.
- Check cable orientation: camera TX to adapter RXD, camera RX to adapter TXD, common GND.
- Logic level must be 3.3V; 5V can damage the camera UART.
- If the PL2303 stalled, rebind the driver:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
sleep 1
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

### Installer reports "existing flash CRC mismatch"

If the `--old` image is not byte-identical to the current ROOTFS in flash, the script stops for safety. Read the current ROOTFS from flash (`sf read 0x22000000 0x50000 0x150000`) and use the correct old image, or write the full image from an SD card. Never write an unverified diff with `sf write`.

### Camera does not boot after flashing

- If U-Boot is still reachable, inspect ROOTFS with `sf probe 0`, `sf read ...`, `crc32 ...` and rewrite a known good image.
- If kernel partitions were not touched, the boot problem is most likely in ROOTFS; revert to a known good `--old`/backup image.
- With the original 16 MB SPI flash backup you can restore all partitions, but that also erases Wi-Fi settings.

### `pyserial` / port permission error

```sh
python3 -m pip install pyserial
ls -l /dev/ttyUSB0
# if needed:
sudo usermod -aG dialout "$USER"   # open a new session
```

## Build / packaging

### `c201web` does not build

- Check that `python3 -m pip show ziglang` reports **0.13.0**.
- Check that `mi.c`, `mi.h` and `iq_groups.h` are in `src/`.
- Target `arm-linux-musleabihf`, `-static` and `-pthread` are required.

### `motor` does not link

- `HW_DIR` must contain `libdevice_hal.so` and `libc.so.0`.
- `arm-linux-gnueabihf-ld` must be installed (`binutils-arm-linux-gnueabihf`).
- Link against the camera's uClibc dynamic loader (`/lib/ld-uClibc.so.0`); do not mix with Zig's musl dynamic loader.

### `pack-rootfs.sh` fails

- If `src/ap.conf` is missing, run `cp src/ap.conf.example src/ap.conf`.
- `BASE_ROOTFS` must have the `/bin`, `/etc`, `/usr`, `/mnt` layout and `/etc/init.d/rcS`.
- `WPA_DIR` must contain `wpa_supplicant` and `wpa_cli` binaries.
- If the image exceeds 1,376,256 bytes, remove unnecessary files from the base tree.

### Voice pack exceeds budget

`tools/build_voice_pack.py` writes a fixed 33,859-byte container. Shorten the texts or increase the `rate` value. The 13 clip order is fixed by web.c (setup announcement, address sentence, "Address", 0–9).

## Quick diagnostics

```sh
# State
curl -s http://CAMERA_IP/state

# Selected fields
curl -s http://CAMERA_IP/state | python3 -c 'import sys,json; s=json.load(sys.stdin); print({k:s[k] for k in ("setup","h","mode","lamp","motor","mic","frames","g60","g80","g81")})'

# Latest frame
curl -s http://CAMERA_IP/frame.jpg -o /tmp/c201.jpg && file /tmp/c201.jpg

# PTZ test (right, default speed, stops automatically after 500 ms)
curl -s -X POST -H 'X-C201: 1' --data '0' http://CAMERA_IP/ptz

# Set resolution to 720p (camera restarts)
curl -s -X POST -H 'X-C201: 1' --data '720' http://CAMERA_IP/res
```

If a problem remains unexplained, keep your original flash backup and change one thing at a time so you can identify which step caused it.
