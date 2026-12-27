"""Cut Lebu's bark, sneeze and crunch from public-domain (CC0) recordings for the small Mosaico speaker.
usage: recordings.py SOURCE_DIR     needs ffmpeg. SOURCE_DIR holds the files named below; docs/credits.md says where they come from."""
from pathlib import Path
import subprocess
import sys
import wave

import numpy as np

RATE = 16000
DEST = Path(__file__).resolve().parents[1] / 'firmware' / 'sounds'


def load(path, speed=1.0, low=250):
    """speed raises the pitch as well, which makes the animal sound smaller. Nothing below `low` reaches this speaker anyway."""
    to = f'highpass=f={low}:p=2,aresample=48000,asetrate={round(48000 * speed)},aresample={RATE}'
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', str(path), '-ac', '1', '-af', to, '-f', 'f32le', '-'],
                         capture_output=True, check=True, stdin=subprocess.DEVNULL).stdout
    return np.frombuffer(raw, np.float32).astype(float)


def cut(x, start, end, fade=20):
    """Milliseconds. A quick fade in and a longer one out, so neither end clicks."""
    y = x[int(start * 16):int(end * 16)].copy()
    y[:32] *= np.linspace(0, 1, 32)
    y[-fade * 16:] *= np.cos(np.linspace(0, np.pi / 2, fade * 16)) ** 2
    return y / np.abs(y).max()


def join(*parts):
    """parts: (start in ms, loudness, samples)"""
    out = np.zeros(max(int(at * 16) + len(x) for at, _, x in parts))
    for at, gain, x in parts:
        out[int(at * 16):int(at * 16) + len(x)] += gain * x
    return out


def save(name, x):
    pcm = np.rint(x / np.abs(x).max() * 32767 * 10 ** (-3 / 20)).astype('<i2')
    with wave.open(str(DEST / f'{name}.wav'), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', ''))
        f.writeframes(pcm.tobytes())
    print(f'{name}: {len(pcm) / 16:.0f} ms')


if __name__ == '__main__':
    src = Path(sys.argv[1])
    save('bark', cut(load(src / 'Bark.ogg'), 0, 225, 60))
    speed = 1.35
    sneeze = load(src / 'sneeze.ogg', speed)
    save('sneeze', cut(sneeze, 415 / speed, 700 / speed, 70))     # only the burst: the breath before it is plainly a person
    first, second = load(src / 'crunch.4.ogg', 1.1), load(src / 'crunch.6.ogg', 1.1)
    save('crunch', join((0, 1, cut(first, 115, 320, 60)), (230, .7, cut(second, 165, 390, 80))))
