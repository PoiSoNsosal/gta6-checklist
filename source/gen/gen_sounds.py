# -*- coding: utf-8 -*-
"""Мягкие звуки для порта на C++ (16-bit mono 44.1k WAV) -> assets/sounds/*.wav."""
import math, os, struct, wave

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'assets', 'sounds')
os.makedirs(OUT, exist_ok=True)
SR = 44100


def synth(parts, dur, amp=0.3, lp=0.35, attack=0.006):
    """parts: [(freq, start, length, kind)] — kind: 's' sine, 't' triangle-ish, 'h' soft harmonic."""
    n = int(SR * dur)
    buf = [0.0] * n
    for freq, start, length, kind in parts:
        s0 = int(start * SR)
        m = min(int(length * SR), n - s0)
        if m <= 0:
            continue
        for i in range(m):
            t = i / SR
            ph = 2 * math.pi * freq * t
            if kind == 's':
                v = math.sin(ph)
            elif kind == 't':
                v = (2 / math.pi) * math.asin(math.sin(ph)) * 0.8
            else:  # мягкие гармоники
                v = math.sin(ph) + 0.25 * math.sin(2 * ph) + 0.08 * math.sin(3 * ph)
            env = math.exp(-t / (length * 0.33))
            att = min(1.0, t / attack) if attack > 0 else 1.0
            buf[s0 + i] += amp * v * env * att
    # one-pole low-pass, чтобы убрать резкость
    y = 0.0
    out = [0.0] * n
    for i in range(n):
        y += lp * (buf[i] - y)
        out[i] = y
    # нормировка по пику
    peak = max(1e-9, max(abs(v) for v in out))
    k = min(1.0, 0.62 / peak)
    return [max(-1.0, min(1.0, v * k)) for v in out]


def save(name, samples):
    path = os.path.join(OUT, name + '.wav')
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b''.join(struct.pack('<h', int(v * 32767)) for v in samples))
    print('%-8s %.2fs %d B' % (name, len(samples) / SR, os.path.getsize(path)))


save('check', synth([(880, 0.0, 0.30, 'h'), (1318.5, 0.055, 0.34, 's')], 0.34, 0.34))
save('uncheck', synth([(659.3, 0.0, 0.22, 'h'), (440, 0.04, 0.22, 's')], 0.24, 0.26))
save('click', synth([(1480, 0.0, 0.055, 's')], 0.05, 0.12, lp=0.5, attack=0.002))
save('tab', synth([(660, 0.0, 0.11, 'h')], 0.12, 0.18, lp=0.25))
save('open', synth([(392, 0.0, 0.30, 'h'), (523.25, 0.05, 0.32, 'h'), (659.25, 0.10, 0.36, 'h')], 0.42, 0.30))
save('close', synth([(523.25, 0.0, 0.26, 'h'), (392, 0.045, 0.30, 'h')], 0.32, 0.26))
save('found', synth([(784, 0.0, 0.32, 'h'), (987.8, 0.055, 0.34, 'h'), (1174.7, 0.11, 0.52, 's')], 0.62, 0.30))
save('warn', synth([(329.6, 0.0, 0.30, 't'), (293.7, 0.13, 0.36, 't')], 0.55, 0.30, lp=0.2))
save('gps', synth([(880, 0.0, 0.11, 's'), (1174.7, 0.07, 0.16, 's')], 0.24, 0.22))
