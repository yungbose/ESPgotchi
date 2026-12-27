#!/usr/bin/env python3
"""What a pour sounds like: the blocks pour in the device, those that sound light up, and every sound lands on a strip that scrolls.

score.py DIR OUT.webp|OUT.png       DIR is what tools/score.sh made from films/score.txt

Which block, which sound and how loud are the app's own. A dark square is a note; a pale one is the bead that every sounding hit has. Higher up is a
higher pitch, bigger is louder. Added here: the
silent blocks are dimmed, the sounding ones glow, and her empty LCD says which side of the screen is low and which is high. Needs numpy, Pillow, ffmpeg and img2webp."""
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
from layers import FPS, H, W, card, film, melted, webp
from film import INK, LCD, SHADE
from pixels import cells

FROM, TO, FADE, STILL, QUALITY = 4.6, 8.6, .3, 5.9, 50
LIT = (255, 240, 190)
DIM = np.full((480, 480, 1), .5)
DIM[84:396, 84:396] = .85              # her LCD, less
BEAD = (120, 134, 96)
DEVICE = 588                            # the square the device turns in
TOP, FOOT, NOW, SPEED = 606, 770, 630, 170      # the strip, where a sound lands on it, and how fast it goes, in pixels
NOTES = [587.3, 659.3, 784, 880, 987.8, 1174.7, 1318.5, 1568, 1760, 1975.5]      # as in tools/beads.py, in Hz
BEADS = [820 * 2.3 ** ((i + .3) / 8) for i in range(8)]


def height(hz):
    lo, hi = np.log(560), np.log(2080)
    return FOOT - (np.log(hz) - lo) / (hi - lo) * (FOOT - TOP)


class Score:
    def __init__(self, src):
        self.src = Path(src)
        self.flash = np.memmap(self.src / 'flash.gray', np.uint8, 'r').reshape(-1, 480, 480)
        self.marks = []                 # (when, height, side, is a note)
        for line in open(self.src / 'score.txt'):
            t, played, bead, bead_gain, note, note_gain = (float(v) for v in line.split())
            if not played or not FROM <= t < TO:
                continue
            self.marks.append((t, height(BEADS[int(bead)]), 3 + 40 * bead_gain, False))
            if note >= 0:
                self.marks.append((t, height(NOTES[int(note)]), 9 + 56 * note_gain, True))
        self.marks.sort(key=lambda m: m[3])
        self.film = film.Film(self.src, DEVICE)
        states = np.loadtxt(self.src / 'hand.txt')[round(FROM * 60):round(TO * 60), 6]
        if (states != 1).any():
            sys.exit('score.py: she is not in loose blocks for the whole loop')

    def strip(self, f, t):
        d = ImageDraw.Draw(f)
        for n in range(5):
            y = round(TOP + (FOOT - TOP) * n / 4)
            d.rectangle((0, y, NOW, y + 1), fill=SHADE)
        d.rectangle((NOW, TOP - 12, NOW + 2, FOOT + 12), fill=INK)
        long = TO - FROM
        for when, y, side, note in self.marks:
            for again in (0, 1):                    # the last time round is still going past
                age = (t - when) + again * long
                x = NOW - age * SPEED
                if age < 0 or x < -20:
                    continue
                new = max(0., 1 - age / .3)
                s = side * (1 + .5 * new * new)
                old = INK if note else BEAD
                colour = tuple(round(a + (b - a) * new) for a, b in zip(old, LIT))
                box = (round(x - s / 2), round(y - s / 2), round(x + s / 2), round(y + s / 2))
                if note:
                    d.rectangle((box[0] - 2, box[1] - 2, box[2] + 2, box[3] + 2), fill=INK if new > .1 else LCD)
                d.rectangle(box, fill=colour)
        for text, y in (('high', TOP - 4), ('low', FOOT - 22)):
            for a, b in cells(text)[0]:
                d.rectangle((NOW + 16 + a * 3, y + b * 3, NOW + 18 + a * 3, y + b * 3 + 2), fill=INK)

    def frames(self, start, end):
        plain = self.film.frame

        def lit(i, screen):
            on = Image.fromarray(np.array(self.flash[i]))
            glow = np.asarray(on.filter(ImageFilter.GaussianBlur(10)), float)[..., None] * 1.6
            on = np.asarray(on, float)[..., None] / 255
            s = np.asarray(screen, float) * DIM
            s = s + (np.array(LIT) - s) * np.minimum(1, on * 1.25) + glow * np.array(LIT) / 255
            s = Image.fromarray(np.clip(s, 0, 255).astype(np.uint8))
            d = ImageDraw.Draw(s)
            for text, x in (('low', 114), ('high', 366 - cells('high')[1] * 5)):
                for a, b in cells(text)[0]:
                    d.rectangle((x + a * 5, 222 + b * 5, x + a * 5 + 3, 222 + b * 5 + 3), fill=INK)
            out = Image.new('RGB', (W, H), LCD)
            out.paste(plain(i, s), ((W - DEVICE) // 2, 4))
            return out
        self.film.frame = lit
        yield from self.film.frames(FPS, start, end)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, out = sys.argv[1:]
    film.CASE = .84
    if out.endswith('.png'):
        s = Score(src)
        f = next(iter(s.frames(STILL, STILL + 1)))
        s.strip(f, STILL)
        f.putalpha(card())
        f.save(out)
    else:
        s = Score(src)
        frames = melted(s.frames(FROM, TO), round(FADE * FPS))
        for n, f in enumerate(frames):              # after the melting: the strip goes round without a join
            s.strip(f, FROM + n / FPS)
        first = round((STILL - FROM) * FPS)         # it opens on the still, so that it says something before it has loaded
        webp(frames[first:] + frames[:first], out, FPS, QUALITY)


if __name__ == '__main__':
    main()
