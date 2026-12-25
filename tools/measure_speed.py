#!/usr/bin/env python3
"""Measure C201 PTZ speed selectors from image motion.

Usage:
  C201_URL=http://192.168.1.6 python3 tools/measure_speed.py 0 1 2 3 4 5 6 7 a b c d
or:
  python3 tools/measure_speed.py --url http://192.168.1.6 d 7
Requirements: numpy, Pillow, curl.
"""
import argparse
import io
import os
import subprocess
import time

import numpy as np
from PIL import Image


def get_frame(base):
    for _ in range(30):
        r = subprocess.run(['curl', '-sS', '-m', '4', base + '/frame.jpg?' + str(time.time())],
                           capture_output=True)
        if r.returncode == 0 and len(r.stdout) > 1000:
            try:
                return Image.open(io.BytesIO(r.stdout)).convert('L')
            except Exception:
                pass
        time.sleep(0.1)
    raise RuntimeError('no frame')


def post(base, path, body):
    r = subprocess.run(['curl', '-sS', '-m', '3', '-X', 'POST', '-H', 'X-C201: 1',
                        '--data', str(body), base + path], capture_output=True)
    if r.returncode:
        raise RuntimeError(r.stderr.decode()[:80])
    return r.stdout


def state(base):
    return subprocess.run(['curl', '-sS', '-m', '3', base + '/state'],
                          capture_output=True).stdout.decode()


def phase_shift(a, b):
    A = np.fft.rfft2(a)
    B = np.fft.rfft2(b)
    R = A * np.conj(B)
    R /= np.maximum(np.abs(R), 1e-9)
    c = np.fft.irfft2(R, s=a.shape)
    idx = np.unravel_index(np.argmax(c), c.shape)
    dy = idx[0] if idx[0] <= a.shape[0] // 2 else idx[0] - a.shape[0]
    dx = idx[1] if idx[1] <= a.shape[1] // 2 else idx[1] - a.shape[1]
    return dx, dy, float(c[idx] / max(1e-9, c.size))


def measure(base, code, dirn=0, hold=.30):
    before = np.asarray(get_frame(base).resize((480, 270)), dtype=np.float32)
    before -= before.mean()
    before *= np.outer(np.hanning(270), np.hanning(480))
    t0 = time.time()
    post(base, '/ptz', f'{dirn}{code}')
    while time.time() - t0 < hold:
        time.sleep(.12)
        post(base, '/ptz', f'{dirn}{code}')
    post(base, '/ptz', 'S')
    time.sleep(.15)
    after = np.asarray(get_frame(base).resize((480, 270)), dtype=np.float32)
    after -= after.mean()
    after *= np.outer(np.hanning(270), np.hanning(480))
    dx, dy, peak = phase_shift(after, before)
    return dx, dy, peak


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--url', default=os.environ.get('C201_URL', 'http://192.168.1.6'))
    ap.add_argument('codes', nargs='*', default=['0', '1', '2', '3', '4', '5', '6', '7'])
    a = ap.parse_args()
    base = a.url.rstrip('/')
    print(state(base))
    for c in a.codes:
        try:
            dx, dy, pk = measure(base, c, 0, .30)
            time.sleep(.15)
            measure(base, c, 1, .30)
            print(f'speed {c}: dx={dx} dy={dy} peak={pk:.3f}', flush=True)
            time.sleep(.15)
        except Exception as e:
            print('speed', c, 'ERR', e, flush=True)


if __name__ == '__main__':
    main()
