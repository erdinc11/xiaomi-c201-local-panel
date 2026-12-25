#!/usr/bin/env python3
"""Build the C201 voice announcement pack (/etc/ip.ulaw).

13 clips, 4-bit IMA ADPCM, fixed 33,859-byte C2AU container:
  0: setup AP, no client connected   (short setup announcement)
  1: setup AP, client connected      (address sentence)
  2: the word "Address"
  3..12: digits 0-9
The order matches the playback logic in web.c exactly.

Requirements (macOS): `say` command and `ffmpeg`.
Usage:
  python3 tools/build_voice_pack.py src/ip.ulaw
  python3 tools/build_voice_pack.py src/ip.ulaw tools/voice.json
"""
import json
import os
import struct
import subprocess
import sys
import tempfile

PACK_SIZE = 33859
STEP = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
    253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
    10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767,
]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]

DEFAULTS = {
    'voice': 'Daniel',
    'rate': 260,
    'setup_no_client': 'Setup network active.',
    'setup_with_client': 'Address: one ninety-two dot one sixty-eight dot one dot one.',
    'address_word': 'Address',
    'digits': ['zero', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine'],
}


def synth(text, voice, rate, tmpdir, threshold=400):
    aiff = os.path.join(tmpdir, 'clip.aiff')
    subprocess.run(['say', '-v', voice, '-r', str(rate), '-o', aiff, text], check=True)
    raw = subprocess.check_output([
        'ffmpeg', '-v', 'error', '-i', aiff, '-f', 's16le', '-ac', '1', '-ar', '8000', '-'
    ])
    samples = list(struct.unpack('<%dh' % (len(raw) // 2), raw))
    start, end = 0, len(samples)
    while start < len(samples) and abs(samples[start]) < threshold:
        start += 1
    while end > start and abs(samples[end - 1]) < threshold:
        end -= 1
    start = max(0, start - 40)
    end = min(len(samples), end + 120)
    samples = samples[start:end]
    fade = min(40, len(samples))
    for i in range(fade):
        samples[i] = int(samples[i] * i / fade)
        samples[-1 - i] = int(samples[-1 - i] * i / fade)
    return samples


def encode(samples):
    pred = 0
    idx = 0
    out = bytearray()
    n = len(samples)
    for i in range(0, n, 2):
        byte = 0
        for k in range(2):
            target = samples[i + k] if i + k < n else 0
            step = STEP[idx]
            best = None
            for code in range(16):
                diff = step >> 3
                if code & 4:
                    diff += step
                if code & 2:
                    diff += step >> 1
                if code & 1:
                    diff += step >> 2
                p2 = pred - diff if code & 8 else pred + diff
                p2 = max(-32768, min(32767, p2))
                err = abs(target - p2)
                if best is None or err < best[0]:
                    best = (err, code, p2, idx + IDX[code])
            _, code, pred, ni = best
            idx = max(0, min(88, ni))
            byte |= code << (4 * k)
        out.append(byte)
    return bytes(out)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    out_path = sys.argv[1]
    cfg = dict(DEFAULTS)
    if len(sys.argv) > 2:
        with open(sys.argv[2], encoding='utf-8') as f:
            cfg.update(json.load(f))
    if len(cfg['digits']) != 10:
        raise SystemExit('digits must contain exactly 10 items (0-9).')
    texts = [
        cfg['setup_no_client'],
        cfg['setup_with_client'],
        cfg['address_word'],
    ] + [str(d) for d in cfg['digits']]

    clips = []
    with tempfile.TemporaryDirectory() as tmp:
        for i, text in enumerate(texts):
            pcm = synth(text, cfg['voice'], cfg['rate'], tmp)
            enc = encode(pcm)
            clips.append((text, pcm, enc))
            print(f'{i:2d}: {len(pcm)/8000:.2f}s  {len(enc):5d}B  {text}')

    header = 4 + (len(clips) + 1) * 4
    offsets = []
    data = bytearray()
    pos = header
    for _, _, enc in clips:
        offsets.append(pos)
        data += enc
        pos += len(enc)
    offsets.append(pos)
    total = pos
    print(f'total: {total} bytes / budget: {PACK_SIZE} bytes')
    if total > PACK_SIZE:
        raise SystemExit('Pack exceeds budget; shorten texts or increase speech rate.')

    pack = bytearray(PACK_SIZE)
    pack[:4] = b'C2AU'
    for i, off in enumerate(offsets):
        struct.pack_into('<I', pack, 4 + i * 4, off)
    pack[header:header + len(data)] = data
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, 'wb') as f:
        f.write(pack)
    print(f'written: {out_path} ({len(clips)} clips, {PACK_SIZE} bytes)')


if __name__ == '__main__':
    main()
