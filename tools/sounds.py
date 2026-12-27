"""Make the clicks, the pop and the squeak of pushing her back into the LCD. These were chosen by ear: leave them as they are.
Her bark, sneeze and crunch are recordings: see recordings.py. Everything else: beads.py."""
from pathlib import Path
import wave

import numpy as np

RATE = 16000
DEST = Path(__file__).resolve().parents[1] / "firmware" / "sounds"
rng = np.random.default_rng(8311)
tau = 2 * np.pi


def time(ms):
    return np.arange(ms * 16) / RATE


def save(name, x):
    # Land on zero at both ends, including the noisy effects.
    edge = np.sin(np.linspace(0, np.pi / 2, 16)) ** 2
    x[:16] *= edge
    x[-16:] *= edge[::-1]
    pcm = np.rint(x * (32767 * 10 ** (-3 / 20) / np.max(np.abs(x))))
    with wave.open(str(DEST / (name + ".wav")), "wb") as wav:
        wav.setparams((1, 2, RATE, 0, "NONE", ""))
        wav.writeframes(pcm.astype("<i2").tobytes())


def air(t, centre, width):
    f = np.fft.rfftfreq(t.size, 1 / RATE)
    shape = np.exp(-.5 * ((f - centre) / width) ** 2)
    shape[f < 300] = 0
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(t.size)) * shape)
    return x / x.std()


def phase(hz):
    return np.cumsum(hz) * (tau / RATE)


def blocks():
    for i, hz in enumerate([870, 1090, 1350, 1580]):
        t = time(38 - 4 * i)
        p = tau * hz * t
        wood = np.sin(p) + .51 * np.sin(1.57 * p) + .22 * np.sin(2.74 * p)
        save(f"click{i}", wood * np.exp(-(125 + 12 * i) * t)
             + .26 * air(t, 2800, 1100) * np.exp(-620 * t))

    rng.standard_normal(180 * 16)      # a thump that is gone: the pop keeps the noise that was chosen
    t = time(90)
    p = phase(420 + 770 * np.exp(-57 * t))
    save("pop", (np.sin(p) + .26 * np.sin(2 * p)) * np.exp(-57 * t)
         + .18 * air(t, 1700, 600) * np.exp(-180 * t))


def squeak():
    t = time(220)
    p = phase(1050 + 770 * np.sin(np.pi * t / .22) + 48 * np.sin(tau * 39 * t))
    save("squeak", np.sin(np.pi * t / .22) ** .7
         * (np.sin(p) + .23 * np.sin(2 * p) + .11 * air(t, 2500, 700)))


if __name__ == "__main__":
    DEST.mkdir(exist_ok=True)
    blocks()
    squeak()
