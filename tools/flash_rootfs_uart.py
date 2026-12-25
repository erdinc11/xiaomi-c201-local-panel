#!/usr/bin/env python3
"""Update the C201 ROOTFS partition over UART + U-Boot without an SD card.

How it works:
  1. U-Boot is captured by sending Enter during boot (bootdelay=0).
  2. The current ROOTFS in flash is read into RAM and verified against `--old`.
  3. Differing 32-bit words between `--old` and `--new` are written to RAM via `mw`.
  4. The new RAM image CRC is verified; the partition is erased/written/read back.
  5. The CRC is verified again and the camera is reset.

This method is fast when compressed squashfs blocks are patched while preserving
their on-disk sizes. Requirement: pip install pyserial

Usage:
  python3 tools/flash_rootfs_uart.py --old old-rootfs.bin --new new-rootfs.bin
  python3 tools/flash_rootfs_uart.py --old ... --new ... --health-url http://192.168.1.6/state
Then restart the camera (power cycle or POST /res from the panel) or use
--assume-uboot when it is already waiting at the U-Boot prompt.
"""
import argparse
import re
import sys
import time
import urllib.request
import zlib

try:
    import serial
except ImportError:
    raise SystemExit('pyserial is required: python3 -m pip install pyserial')

RAM = 0x22000000
CHUNK_WORDS = 4


def crc32(b):
    return zlib.crc32(b) & 0xffffffff


def parse_int(x):
    return int(x, 0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', default='/dev/ttyUSB0')
    ap.add_argument('--old', required=True, help='Current ROOTFS partition image (0x150000 bytes)')
    ap.add_argument('--new', required=True, help='New ROOTFS partition image (same size)')
    ap.add_argument('--offset', type=parse_int, default=0x50000)
    ap.add_argument('--size', type=parse_int, default=0x150000)
    ap.add_argument('--prompt', default='moshontek # ')
    ap.add_argument('--assume-uboot', action='store_true',
                    help='Camera is already at the U-Boot prompt; skip boot wait')
    ap.add_argument('--boot-timeout', type=int, default=900)
    ap.add_argument('--health-url', default='',
                    help='Optional: http://CAMERA_IP/state (checks motor:1)')
    a = ap.parse_args()

    PROMPT = a.prompt.encode()
    old = open(a.old, 'rb').read()
    new = open(a.new, 'rb').read()
    if len(old) != a.size or len(new) != a.size:
        raise SystemExit(f'Image size must be {a.size}: old={len(old)} new={len(new)}')
    if a.size % 4:
        raise SystemExit('Partition size must be a multiple of 4 bytes.')
    old_crc, new_crc = crc32(old), crc32(new)
    if old == new:
        raise SystemExit('old and new are identical; nothing to do.')
    words = []
    for i in range(0, a.size, 4):
        x, y = old[i:i + 4], new[i:i + 4]
        if x != y:
            words.append((RAM + i, int.from_bytes(y, 'little')))
    print(f'diff words: {len(words)} | old CRC {old_crc:08x} -> new CRC {new_crc:08x}', flush=True)

    s = serial.Serial(a.port, 115200, timeout=0.002)
    log = lambda *x: print(time.strftime('%H:%M:%S'), *x, flush=True)

    def drain():
        for _ in range(5):
            if not s.read(4096):
                break

    def wait_prompt(timeout=1.0):
        t = time.time()
        data = b''
        while time.time() - t < timeout:
            d = s.read(4096)
            if d:
                data += d
                if PROMPT in data:
                    return data
        return None

    def recover():
        s.write(b'\x03')
        time.sleep(0.03)
        drain()
        s.write(b'\r')
        time.sleep(0.05)
        wait_prompt(0.5)
        drain()

    def send_cmd(cmd, timeout=1.5, max_tries=12):
        cb = cmd.encode()
        for attempt in range(max_tries):
            drain()
            s.write(cb)
            data = b''
            t = time.time()
            while time.time() - t < 0.08:
                d = s.read(4096)
                if d:
                    data += d
                    if len(data) >= len(cb):
                        break
            if data.replace(b'\r', b'').replace(b'\n', b'') != cb:
                if attempt >= max_tries - 2:
                    log('echo bad', attempt, repr(data[:120]))
                recover()
                continue
            s.write(b'\r')
            resp = b''
            t = time.time()
            while time.time() - t < timeout:
                d = s.read(4096)
                if d:
                    resp += d
                    if PROMPT in resp:
                        return resp
            log('prompt timeout', cmd[:60], repr(resp[-80:]))
            recover()
        raise RuntimeError('command failed: ' + cmd[:80])

    def send_line(line, timeout=1.5, max_tries=10):
        cb = line.encode()
        for attempt in range(max_tries):
            drain()
            s.write(cb)
            echo = b''
            t = time.time()
            while len(echo) < len(cb) and time.time() - t < 0.09:
                d = s.read(len(cb) - len(echo))
                if d:
                    echo += d
                    if echo != cb[:len(echo)]:
                        break
            if echo != cb:
                if attempt >= max_tries - 2:
                    log('line echo bad', attempt, len(echo), repr(echo[:80]))
                recover()
                continue
            s.write(b'\r')
            resp = b''
            t = time.time()
            while time.time() - t < timeout:
                d = s.read(4096)
                if d:
                    resp += d
                    if PROMPT in resp:
                        return True
            log('line prompt timeout', line[:60], repr(resp[-80:]))
            recover()
        return False

    try:
        if not a.assume_uboot:
            log('waiting for reboot / U-Boot... (power-cycle the camera)')
            buf = b''
            captured = False
            key_until = 0
            end = time.time() + a.boot_timeout
            while time.time() < end:
                d = s.read(8192)
                now = time.time()
                if d:
                    buf = (buf + d)[-8192:]
                    if not captured and (b'HW Reset' in buf or b'U-Boot 2021' in buf):
                        captured = True
                        key_until = now + 10
                        log('boot detected, sending Enter')
                        buf = b''
                if captured:
                    if now < key_until:
                        s.write(b'\r')
                    if PROMPT in buf:
                        log('U-Boot prompt captured')
                        break
            else:
                raise SystemExit('U-Boot timeout; last output: ' + repr(buf[-200:]))
            time.sleep(0.1)
            drain()
        recover()
        log('synced')

        r = send_cmd('sf probe 0', 2)
        r = send_cmd(f'sf read 0x{RAM:x} 0x{a.offset:x} 0x{a.size:x}', 8)
        if b'Read: OK' not in r:
            raise RuntimeError('sf read failed')
        r = send_cmd(f'crc32 0x{RAM:x} 0x{a.size:x}', 2)
        if f'{old_crc:08x}'.encode() not in r:
            raise RuntimeError('existing flash CRC mismatch: ' + repr(r[-200:]))
        log('existing flash read, CRC verified')

        t0 = time.time()
        chunk = CHUNK_WORDS
        idx = 0
        done = 0
        while idx < len(words):
            part = words[idx:idx + chunk]
            line = ';'.join(f'mw 0x{addr:08x} 0x{val:08x}' for addr, val in part)
            if not send_line(line, 1.5, 10):
                if chunk > 1:
                    log('chunk failed, reducing size:', chunk, '->', chunk // 2)
                    chunk = chunk // 2 or 1
                    recover()
                    continue
                raise RuntimeError('single mw failed')
            idx += len(part)
            done += len(part)
            if done // 1000 > (done - len(part)) // 1000:
                log(f'patched words: {done}/{len(words)} ({time.time()-t0:.1f}s)')
        log(f'RAM patch complete: {time.time()-t0:.1f}s')

        r = send_cmd(f'crc32 0x{RAM:x} 0x{a.size:x}', 2)
        if f'{new_crc:08x}'.encode() not in r:
            raise RuntimeError('new RAM CRC mismatch: ' + repr(r[-200:]))
        log('new RAM CRC verified')
        r = send_cmd(f'sf erase 0x{a.offset:x} 0x{a.size:x}', 25)
        if b'Erased: OK' not in r:
            raise RuntimeError('sf erase failed: ' + repr(r[-200:]))
        r = send_cmd(f'sf write 0x{RAM:x} 0x{a.offset:x} 0x{a.size:x}', 25)
        if b'Written: OK' not in r:
            raise RuntimeError('sf write failed: ' + repr(r[-200:]))
        r = send_cmd(f'sf read 0x{RAM+0x100000:x} 0x{a.offset:x} 0x{a.size:x}', 25)
        if b'Read: OK' not in r:
            raise RuntimeError('readback failed: ' + repr(r[-200:]))
        r = send_cmd(f'crc32 0x{RAM+0x100000:x} 0x{a.size:x}', 2)
        if f'{new_crc:08x}'.encode() not in r:
            raise RuntimeError('readback CRC mismatch: ' + repr(r[-200:]))
        log('flash write and readback verified; sending reset')
        s.write(b'reset\r')

        end = time.time() + 50
        buf = b''
        online = False
        while time.time() < end:
            d = s.read(4096)
            if d:
                buf += d
                lines = buf.split(b'\n')
                buf = lines.pop()[-4096:]
                for line in lines:
                    if re.search(rb'Authenticate pass|Starting kernel|C201 |motor|wlan0:|udhcpc:|panic|segfault|error|failed|No such file', line, re.I) \
                       and not re.search(rb'passw|psk|ssid|token|key|wifi_pwd', line, re.I):
                        print('boot:', line[:160].decode('utf-8', 'replace'), flush=True)
            if a.health_url:
                try:
                    st = urllib.request.urlopen(a.health_url, timeout=1).read()
                    if b'"motor":1' in st:
                        log('camera online:', st.decode())
                        online = True
                        break
                except Exception:
                    pass
        log('DONE' if online else 'DONE (state URL not verified)')
    finally:
        s.close()


if __name__ == '__main__':
    main()
