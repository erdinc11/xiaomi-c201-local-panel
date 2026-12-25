# HTTP API reference

The camera runs a small HTTP/1.0 server on port `:80` with one thread per connection. All paths are under the same origin.

## Common rules

- **Base URL:** `http://CAMERA_IP/`
- **POST header:** `X-C201: 1` is required; requests without it are rejected.
- **Response body:** `OK` for successful POST requests, `NO` for bad requests (HTTP 400).
- **Body limit:** At most 160 bytes; `Content-Length` must match the exact body length.
- **Response headers:** `Cache-Control: no-store`, `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff`, `Cross-Origin-Resource-Policy: same-origin`, `Content-Length`, `Connection: close`.
- **No authentication.** `X-C201: 1` only prevents accidental form POSTs from browsers; it is not a security boundary. Use the camera only on a trusted local network.
- CORS headers are not sent; the API is used by the same-origin panel.

Example:

```sh
curl -s http://192.168.1.6/state
curl -s -X POST -H 'X-C201: 1' --data '0d' http://192.168.1.6/ptz
curl -s -X POST -H 'X-C201: 1' --data 'S'  http://192.168.1.6/ptz
```

## GET endpoints

### `GET /`

Returns the panel HTML (`/etc/panel.html`). In setup mode the same HTML shows the setup screen. `Content-Type: text/html; charset=utf-8`.

### `GET /state`

Returns camera state as JSON.

```json
{"setup":0,"bad":0,"mute":0,"h":1080,"mode":2,"night":0,"lamp":0,"mic":1,"motor":1,"samples":1000,"frames":100,"ao":0,"iq":38,"iqFail":0,"g60":0,"g80":1,"g81":0,"btn":1,"bn":0}
```

| Field | Type | Meaning |
|---|---|---|
| `setup` | 0/1 | Setup AP mode active (`/tmp/setup`) |
| `bad` | 0/1 | Last Wi-Fi attempt failed (`/tmp/badwifi`) |
| `mute` | 0/1 | Setup announcements muted (`/tmp/mute`) |
| `h` | 360/540/720/1080 | Active resolution height |
| `mode` | 0/1/2 | 0 day, 1 night, 2 auto |
| `night` | -1/0/1 | Current sensor night state; -1 if not determined yet |
| `lamp` | 0/1 | Software state of the IR lamp |
| `mic` | 0/1 | Microphone capture started |
| `motor` | 0/1 | `/bin/motor` helper ready |
| `samples` | number | Total 16 kHz audio samples captured (counter) |
| `frames` | number | Total JPEG frames captured (counter) |
| `ao` | 0/1 | Audio output (announcements) started |
| `iq` | number | Number of IQ groups applied |
| `iqFail` | number | Number of failed IQ groups |
| `g60` | -1/0/1 | Actual sysfs value of GPIO60 (IR lamp) |
| `g80` | -1/0/1 | Actual value of GPIO80 (yellow status LED) |
| `g81` | -1/0/1 | Actual value of GPIO81 (blue status LED) |
| `btn` | 0/1 | Raw button level (GPIO44) |
| `bn` | number | Current consecutive button press count |

### `GET /frame.jpg`

Returns the latest JPEG frame as `image/jpeg`. If the latest frame is older than 3 seconds or no frame exists, it returns `503` with an empty body.

### `GET /audio?start=N`

Returns the live audio stream:

- First 4 bytes: little-endian (`LE`) 32-bit unsigned **absolute sample counter** (pass this back as `start` in the next request).
- Remaining bytes: 16 kHz, mono, signed 16-bit LE PCM samples.
- If `start=0` or `N` is invalid, it returns up to the latest 2400 samples; if the gap exceeds 8192 samples, it again returns the latest 2400 samples.
- On error it may return an empty or short body; the panel resets `cursor=0` and retries.

### `GET /networks`

Meaningful only in setup mode. Returns `wpa_cli scan_results` as `text/plain; charset=utf-8`. Lines are tab-separated:

```text
bssid   frequency   signal_dbm   flags   ssid
aa:bb:cc:dd:ee:ff   2437   -57   [WPA2-PSK-CCMP][ESS]   \x4c\x69\x76\x69\x6e\x67
```

SSID bytes are escaped as `\xNN` UTF-8 bytes; the panel decodes them. In normal mode the file is missing and the endpoint returns `400 NO`.

### Other GET paths

Unknown paths return `400 NO`. In setup mode, all GET requests other than `/networks` return the panel HTML (`/` and other paths).

## POST endpoints

POST requests accept the control endpoints below only when **setup mode is off**. In setup mode only `/join` and `/mute` are accepted; other POST requests return `400 NO`.

### `POST /ptz`

The body is 1 or 2 bytes:

| Body | Meaning |
|---|---|
| `S` | Stop |
| `0` | Right |
| `1` | Left |
| `2` | Up |
| `3` | Down |
| `0..3` + speed character | Direction with a speed for that move |

- The speed character is the second byte: `0..7` built-in speeds, `a..h` overclock (a=160, b=140, c=120, **d=100**, e=80, f=60, g=40, h=20 register C value; base speed 6). If omitted, the saved default speed (`/mnt/data/c201.ptzspeed`) is used.
- The installed default is `d`. The fastest reliable level is `d`; levels `e..h` did not move in testing and are not recommended.
- A move command returns `OK` after the motor helper acknowledges with `Y`. If the motor is not ready it returns `400 NO`.
- The motor helper stops automatically **500 ms** after the last command for safety. A single `curl` command therefore moves for at most ~500 ms; the panel repeats the command every 200 ms while held and sends `S` on release.
- Each new movement wakes the driver and re-applies the speed (the driver sleeps after `stop`).

### `POST /speed`

Send one character: `0..7` or `a..h`. The value is written to `/mnt/data/c201.ptzspeed` and used by later `/ptz` commands without an explicit speed. An invalid body or write error returns `400 NO`; it does not start movement.

### `POST /mode`

One character: `0` day, `1` night, `2` auto.

- The preference is written to `/mnt/data/c201.mode`.
- The lamp follows the mode: day `lamp=0`, night `lamp=1`, auto uses the current `night` state (`night==1` → 1).
- Sending the same mode again returns `OK` without rewriting the file, but still updates the lamp.

### `POST /lamp`

One character: `0` off, `1` on. Drives GPIO60 and writes `/mnt/data/c201.lamp`. Both valid values return `OK`.

### `POST /res`

Resolution height: `360`, `540`, `720` or `1080` as text (e.g. body `1080`).

- If the height is already active, it returns `OK` and does not reboot.
- Otherwise the value is written to `/mnt/data/c201.try`, `OK` is sent, and the camera reboots after about 0.5 seconds.
- On boot, if 5 JPEG frames arrive at the new height, `/mnt/data/c201.height` is updated; if no frame arrives within 13 seconds, the camera returns to the previous saved height. If that saved height also fails, it falls back to 360p.
- Invalid values return `400 NO`.

### `POST /join` (setup mode only)

Body: `SSID\npassword` (a real newline character, not the two characters `\n`).

- SSID must be 1–32 bytes; any byte is accepted and written as hex (`ssid=...`) in the wpa_supplicant configuration.
- The password can be empty (open network) or 8–63 bytes; it must not contain CR. Open networks get `key_mgmt=NONE`, others get `psk="..."`.
- On success the temporary configuration is written to `/tmp/trial` and `OK` is returned; `c201net` picks up the network for a trial. The connection result is shown asynchronously when the panel reloads.
- Returns `400 NO` outside setup mode.

### `POST /mute` (setup mode only)

Body `1` creates `/tmp/mute`; any other value removes it (announcements enabled). Returns `400 NO` outside setup mode.

## Status and error summary

| Status | Meaning |
|---|---|
| `200 OK` + `OK` | POST succeeded |
| `400 Error` + `NO` | Invalid body/path, missing `X-C201: 1`, motor not acknowledged or mode not allowed |
| `503 Error` + empty | No valid JPEG frame yet or frame older than 3 seconds |
| `200` + HTML | Panel (GET `/`) |
| `200` + binary | JPEG or audio stream |

## Small notes

- The server uses HTTP/1.0 and closes the connection on every response (`Connection: close`).
- One thread is created per connection; slow clients do not block other requests. The output buffer is locked.
- The request header buffer is 4096 bytes; longer requests are not processed.
- POST bodies cannot contain embedded NUL bytes (`strlen(body) == n` check).
- The panel sends POST requests with `fetch`; do not forget the `X-C201: 1` header.
