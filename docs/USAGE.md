# Usage guide

After the camera boots, open `http://CAMERA_IP/` in a browser. There are two screens: **monitor** and **Wi-Fi setup**.

## 1. Monitor screen

![Desktop panel](../assets/images/panel-desktop.png)

### Video and status

- The image is the latest frame from the on-camera JPEG encoder. The panel requests the next frame as soon as the previous one downloads; if the connection drops it retries every 1.2 seconds.
- The **Live / Waiting** badge in the top-left shows the stream state; the clock in the top-right shows the browser's time.
- The **Refresh** button in the bottom-left immediately reloads the stream and state.
- The footer shows the active resolution (`1080p` etc.), connection state and date.

### Tools

| Button | What it does | Details |
|---|---|---|
| **Take photo** | Downloads the latest frame as `C201-<time>.jpg` | Enabled only while the stream is live |
| **Fullscreen** | Makes the viewer fullscreen | Press `Esc` or click again to exit |
| **Sound off / on** | Live audio monitor from the camera | 16 kHz mono PCM; the browser may ask for audio permission; closes when the tab is hidden |

### PTZ — camera direction

![PTZ demo](../assets/gifs/ptz-demo.gif)

- Movement starts as soon as a direction button is pressed; while held, the panel refreshes the same direction every 200 ms.
- Releasing the pointer, losing focus, hiding the window or closing the page sends **`S` (stop)** immediately.
- The `← ↑ → ↓` keys work the same way (when a text field is not focused).
- A short tap on a touchscreen moves for about 110 ms; holding moves continuously.
- The motor helper stops itself if no command arrives for 500 ms; the 200 ms refresh keeps it alive while held.

Speed selection is not a separate button in the panel; the default speed is read from `/mnt/data/c201.ptzspeed`. For development/measurement the API accepts `POST /speed` or a second character in `POST /ptz`. The fastest reliable level measured is `d`; levels `e..h` did not move. See [API.md](API.md).

> Reaching mechanical limits can darken the image. Do not hold the same direction for a long time; if needed, change resolution to restart the camera or move in the opposite direction.

## 2. Night vision and night light

![Mode and lamp demo](../assets/gifs/modes-demo.gif)

### Modes

| Button | Mode | Behavior |
|---|---|---|
| **Auto** | `mode=2` | Switches between day and night using AE brightness/exposure with hysteresis, counters and a 20-second transition cooldown. Runs one full day/night cycle after boot to settle the sensor. |
| **Day** | `mode=0` | Day filter; turns the IR lamp off. |
| **Night** | `mode=1` | Night mode; turns the IR lamp on. |

The selection is saved in `/mnt/data/c201.mode` and restored on boot. The small label at the top-right (`Night` / `Day`) shows the current sensor state.

### Night light (IR LED)

- The **Night light** button toggles the front IR LED (GPIO60); the state is stored in `/mnt/data/c201.lamp`.
- Changing the mode updates the lamp: Day → off, Night → on, Auto → follows the current night state.
- Manual on/off does not change the mode preference; it stays until the next mode change.

### Status LEDs

At boot `c201web` sets GPIO80 to 1 (yellow) and GPIO81 to 0 (blue). The `/state` fields `g60`, `g80` and `g81` return the actual GPIO values. If the software values are correct but the front LED/IR light does not physically turn on, the front LED/IR board connector or flex cable may be loose after opening the device; inspect the hardware connection.

## 3. Resolution

- Options: **1920×1080**, **1280×720**, **960×540**, **640×360**.
- Changing the selection calls `POST /res`; the panel pauses the stream with a "Camera restarting..." message and waits up to 45 seconds.
- The new height is written to `/mnt/data/c201.try` and the camera reboots. If at least **5 JPEG frames** arrive with the new height, it is persisted in `/mnt/data/c201.height`.
- If no frame arrives within 13 seconds, the camera returns to the previous saved height. If that saved height also fails to start, it falls back to 360p.

## 4. Wi-Fi setup screen

![Wi-Fi setup demo](../assets/gifs/setup-demo.gif)

If the camera cannot connect to its saved network, or after a 15-press reset, it starts the `c201-wifi` setup AP:

- **Address:** `192.168.1.1`
- **Network:** `c201-wifi` (WPA2-PSK, 2.4 GHz)
- **Passphrase:** the value you set in `src/ap.conf`

Screen elements:

| Element | Description |
|---|---|
| **Mute voice** | Silences setup announcements for the current setup session (`POST /mute`). |
| **Nearby networks** | `wpa_cli scan_results` output; strongest signal first. 2.4 GHz networks are listed. |
| Network row | Clicking fills the SSID field; open networks show "Open", others show Strong/Medium/Weak. |
| **Network name** | Pick from the list or type manually (1–32 bytes). |
| **Wi-Fi password** | Leave empty for open networks; 8–63 bytes for secured networks. The eye button shows/hides the password. |
| **Connect** | Sends `ssid\npassword` via `POST /join`; the camera tries the connection. |

Connection flow:

1. Pressing **Connect** stops the setup AP and DHCP service; the camera joins the selected network with `wpa_supplicant` and obtains an IP via DHCP.
2. On success the network is saved to `/mnt/data/c201.net`, setup markers and `/tmp/mute` are cleared, and the camera resumes normal operation.
3. On failure the camera scans again and restarts the `c201-wifi` AP; the panel shows "Connection failed. Check the network name and password."
4. During setup, connect your phone to the same home network and open the IP address assigned to the camera by the router. You can find it in the router's client list or a local network scan.

While in setup mode, live view, PTZ and lamp endpoints are disabled. The setup AP passphrase is fixed in the firmware image; the 15-press reset does not change it.

## 5. Physical reset — 15 presses

With the camera running, press the device button (GPIO44) **15 times** with less than 2 seconds between presses:

1. `c201web` reads the button input with a 25 ms debounce and counts consecutive presses.
2. On the 15th press it deletes `/mnt/data/c201.net`, `/tmp/trial` and `/tmp/sta.conf`, writes `/mnt/data/c201.reset` and reboots the camera.
3. On boot `c201net` sees the reset marker, skips the saved network, scans networks and starts the `c201-wifi` AP.
4. After a new network is saved successfully, `/mnt/data/c201.reset` is removed.

The `/state` fields `btn` and `bn` show the raw button level and the current consecutive press count. The panel loses connection for a few seconds while the camera reboots.

## 6. Voice announcements

| Situation | Announcement |
|---|---|
| Setup AP active, no connected phone | Clip 0 (short setup announcement) every 15 seconds |
| Setup AP active, phone connected | Clip 1 (address sentence) every 15 seconds |
| First home Wi-Fi connection | "Address" + IP address digits, 3 times at 15-second intervals |
| **Mute voice** during setup | Creates `/tmp/mute`; setup announcements are skipped |

- Audio volume is reduced by scaling PCM samples (`s/2`).
- When reading an IP address, dots become short pauses and digits are read individually.
- If `/etc/ip.ulaw` is missing or invalid, announcements are silently disabled and the panel keeps working.
- `tools/build_voice_pack.py` can generate a pack with your own texts.

## 7. Persistent settings and temporary markers

| Path | Meaning |
|---|---|
| `/mnt/data/c201.net` | Saved Wi-Fi network (`wpa_supplicant` network block) |
| `/mnt/data/c201.reset` | 15-press reset marker; forces the AP on next boot |
| `/mnt/data/c201.mode` | Night vision preference: 0 day, 1 night, 2 auto |
| `/mnt/data/c201.lamp` | IR lamp state: 0/1 |
| `/mnt/data/c201.height` | Saved resolution height (360/540/720/1080) |
| `/mnt/data/c201.try` | Trial resolution; removed after a successful boot |
| `/mnt/data/c201.ptzspeed` | Default PTZ speed selector character |
| `/tmp/setup` | Setup AP mode active |
| `/tmp/client` | A client is connected to the setup AP |
| `/tmp/online` | Home Wi-Fi connection completed (DHCP) |
| `/tmp/trial` | New Wi-Fi network tried from the setup screen |
| `/tmp/mute` | Setup announcements muted |
| `/tmp/badwifi` | The last Wi-Fi attempt failed |

These files are written with `umask 077`. Removing a setting file returns it to its default (`ptzspeed` defaults to `7` in code, `mode` to `2`, `height` to `360`).

## 8. Local usage limits

- The panel runs over unencrypted HTTP without authentication; anyone on the same network can access it. Do not expose it to untrusted networks.
- The setup AP is focused on 2.4 GHz; it does not list 5 GHz networks.
- Multiple panel sessions are not restricted, but many simultaneous clients can load the small processor.

