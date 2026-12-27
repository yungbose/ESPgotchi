"""Make her blocks' beads and notes, the burst, the heap and the last block, and cut the rubs and the slurp from recordings.
usage: beads.py            writes firmware/sounds/. Needs ffmpeg and scipy. The mixer adds the room: these are dry on purpose."""
from pathlib import Path
import subprocess
import wave

import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

ROOT = Path(__file__).resolve().parents[1]
DEST, SOURCES = ROOT / 'firmware/sounds', ROOT / 'design/sound-sources'
SR, RATE = 48000, 16000
NOTES = [587.3, 659.3, 784, 880, 987.8, 1174.7, 1318.5, 1568, 1760, 1975.5]
rng = np.random.default_rng(12)


def time(s):
    return np.arange(int(s * SR)) / SR


def band(x, lo, hi):
    return sosfilt(butter(2, [lo, hi], 'band', fs=SR, output='sos'), x)


def mix(to, x, at, gain=1.):
    i = int(at * SR)
    n = min(len(x), len(to) - i)
    to[i:i + n] += x[:n] * gain


def struck(hz, ratios, loud, fade, hard, ms, noise=0., colour=(1500, 6000)):
    """Something small and solid being hit. hard 0..1: a harder hit is brighter and has a sharper edge."""
    t = time(ms / 1000)
    x = sum(a * r ** (-1.1 * (1 - hard)) * np.exp(-t / d) * np.sin(2 * np.pi * hz * r * t + rng.random() * .6)
            for r, a, d in zip(ratios, loud, fade) if hz * r < 7600)
    if noise:
        x = x + noise * (.35 + .65 * hard) * band(rng.standard_normal(len(t)), *colour) * np.exp(-t / .0016)
    a, e = int(SR * (.0011 - .0008 * hard)), int(SR * .004)
    x[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    x[-e:] *= np.linspace(1, 0, e)
    return x


def bead(q, hard):
    """q 0..1: from low to high"""
    return struck(820 * 2.3 ** q, (1, 2.32, 3.9), (1, .42, .2), (.015, .008, .004), hard, 60, .16)


def note(hz, hard=.5, ring=.085, ms=380):
    return struck(hz, (1, 3.98, 9.1), (1, .22, .05), (ring, .02, .006), hard, ms, .05)


def drop(hz, rise, fade, ms):
    t = time(ms / 1000)
    return np.sin(2 * np.pi * np.cumsum(hz * (1 + rise * t / fade)) / SR) * np.exp(-t / fade) * np.minimum(1, t / .0012)


def crushed(x, hold=8, steps=6):
    """as an old game would play it"""
    return np.round(np.repeat(x[::hold], hold)[:len(x)] * steps) / steps


def shower(to, at, n, over, gain):
    for z in over * rng.power(.55, n):
        mix(to, bead(rng.random(), rng.random()), at + z, gain * rng.uniform(.2, 1) * (1 - .7 * z / over))


def save(name, x, peak=-3.):
    y = resample_poly(sosfilt(butter(2, 160, 'high', fs=SR, output='sos'), x), 1, 3)
    edge = 16
    y[:edge] *= np.linspace(0, 1, edge)
    y[-edge * 4:] *= np.linspace(1, 0, edge * 4)
    pcm = np.rint(y / np.abs(y).max() * 32767 * 10 ** (peak / 20)).astype('<i2')
    with wave.open(str(DEST / f'{name}.wav'), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', ''))
        f.writeframes(pcm.tobytes())
    return len(pcm) * 2


def recording(name, start, end, fade=.03):
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', str(SOURCES / name), '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'],
                         capture_output=True, check=True, stdin=subprocess.DEVNULL).stdout
    x = np.frombuffer(raw, np.float32).astype(float)[int(start * SR):int(end * SR)].copy()
    i, j = int(.006 * SR), int(fade * SR)
    x[:i] *= np.linspace(0, 1, i)
    x[-j:] *= np.linspace(1, 0, j)
    return x


def make():
    size = 0
    for i in range(8):
        for letter, hard in zip('abc', (.15, .5, .95)):
            size += save(f'bead{i}{letter}', bead((i + rng.random() * .6) / 8, hard))
    for i, hz in enumerate(NOTES):
        size += save(f'note{i}', note(hz))
    t = time(.075)
    for i, hz in enumerate((784, 987.8, 1174.7, 1318.5, 1568)):
        square = np.sign(np.sin(2 * np.pi * hz * t))
        size += save(f'beep{i}', crushed(sosfilt(butter(2, 3000, 'low', fs=SR, output='sos'), square) * np.exp(-t / .022)))

    # out of the LCD: a climb in the old sound, a pop, and beads
    x, climb = np.zeros(int(1.0 * SR)), time(.42)
    steps = np.repeat([392, 523, 659, 784, 1047, 1319], len(climb) // 6 + 1)[:len(climb)]
    square = np.sign(np.sin(2 * np.pi * np.cumsum(steps) / SR))
    mix(x, crushed(sosfilt(butter(2, 3000, 'low', fs=SR, output='sos'), square)) * np.linspace(.25, .7, len(climb)), 0, .5)
    t = time(.16)
    mix(x, np.sin(2 * np.pi * np.cumsum(300 + 900 * np.exp(-t / .012)) / SR) * np.exp(-t / .03), .42, 1.1)
    shower(x, .44, 60, .5, .7)
    size += save('burst', x)

    t = time(.2)
    flop = np.sin(2 * np.pi * np.cumsum(190 + 170 * np.exp(-t / .02)) / SR) * np.exp(-t / .045)
    x = np.zeros(int(.55 * SR))
    mix(x, flop, 0, .9)
    n = time(.12)
    mix(x, band(rng.standard_normal(len(n)), 500, 1600) * np.exp(-n / .025), 0, .5)
    shower(x, 0, 55, .38, .75)
    size += save('heap', x)

    # her fur coming, 1.4 s from the nose outwards: beads climbing, thick at first and thinning out
    x = np.zeros(int(1.3 * SR))
    for k in range(44):
        z = 1.15 * (k / 44) ** 1.25
        mix(x, bead(np.clip(k / 44 + rng.normal() * .13, 0, 1), .2 + .4 * rng.random()), max(0, z + rng.normal() * .01), .34 - .16 * k / 44)
    size += save('up', x, -7)

    x = np.zeros(int(.16 * SR))
    mix(x, bead(.35, .45), 0, .8)
    mix(x, drop(700, .5, .05, 150), 0, .35)
    size += save('hop', x, -6)
    x = np.zeros(int(.5 * SR))
    mix(x, bead(.8, .5), 0, .45)
    mix(x, note(1174.7, .6, .11, 480), .01, .9)
    size += save('last', x, -6)

    x = np.zeros(int(.26 * SR))
    mix(x, struck(587.3, (1, 1.83, 2.71), (1, .6, .35), (.045, .018, .009), .5, 240, .25), 0, 1.)
    for k in range(6):
        mix(x, bead(rng.random(), .6), .045 * rng.random(), .4)
    size += save('knock', x)
    t = time(.12)
    size += save('pad', band(rng.standard_normal(len(t)), 420, 1100) * np.exp(-t / .016) + .9 * np.sin(2 * np.pi * np.cumsum(420 + 260 * np.exp(-t / .01)) / SR) * np.exp(-t / .024), -7)

    # a finger on glass, one file a stroke, in the order they were rubbed
    for i, (a, b) in enumerate(((.64, .88), (.94, 1.155), (1.32, 1.525), (1.61, 1.925), (2.10, 2.335), (2.61, 3.06))):
        size += save(f'rub{i}', recording('rub-580553.mp3', a, b, .02), -6)
    size += save('slurp', recording('slurp-445974.mp3', .03, .52, .05))
    print(f'{size / 1024:.0f} KB')


if __name__ == '__main__':
    make()
