#!/usr/bin/env python3
"""What a pour sounds like: her loose blocks are shaken and tipped, those that sound light up, and every sound lands on a strip that scrolls.

score.py DIR OUT.webp|OUT.png|OUT.mp4       DIR is what tools/score.sh made. The .mp4 has the sound.

Where the blocks are, which of them sound, what they play and how loud are the app's own. On the strip a dark square is a note, and a pale one is
the bead that every sounding hit has. Higher up is a higher pitch, bigger is louder. Added here: the simple square blocks, without her LCD behind
them, the silent ones darker, and two words that say which side of the screen is low and which is high. Needs numpy, Pillow, ffmpeg and
img2webp."""
import math
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
from layers import FPS, H, W, card, melted, webp
from film import INK, LCD, SHADE, SMOOTH, rounded
from pixels import cells

END, FADE, STILL, QUALITY = 9.4, .4, 7.8, 40
LIT, BEAD, WORDS = np.array((255, 240, 190)), (120, 134, 96), (120, 134, 96)
SIDE, OVER, EDGE, MIDDLE = 442, 2, 8, (W / 2, 300)          # the screen's side, drawn this much larger, its rim, and its place
RING = .3                               # seconds a block goes on glowing
TOP, FOOT, NOW, SPEED = 606, 770, 630, 170      # the strip, where a sound lands on it, and how fast it goes, in pixels
NOTES = [587.3, 659.3, 784, 880, 987.8, 1174.7, 1318.5, 1568, 1760, 1975.5]      # as in tools/beads.py, in Hz
BEADS = [820 * 2.3 ** ((i + .3) / 8) for i in range(8)]


def height(hz):
    lo, hi = math.log(560), math.log(2080)
    return FOOT - (math.log(hz) - lo) / (hi - lo) * (FOOT - TOP)


class Score:
    def __init__(self, src):
        self.src = Path(src)
        self.colours = np.loadtxt(self.src / 'colours.txt')
        self.blocks = np.fromfile(self.src / 'blocks.f32', 'f4').reshape(-1, len(self.colours), 4)
        self.turns = np.loadtxt(self.src / 'turns.txt')
        self.marks, self.rings = [], []         # (when, height, side, is a note), (when, block, is a note)
        for line in open(self.src / 'score.txt'):
            t, block, played, bead, bead_gain, note, note_gain = (float(v) for v in line.split())
            if not played:
                continue
            self.marks.append((t, height(BEADS[int(bead)]), 3 + 40 * bead_gain, False))
            self.rings.append((t, int(block), note >= 0))
            if note >= 0:
                self.marks.append((t, height(NOTES[int(note)]), 9 + 56 * note_gain, True))
        self.marks.sort(key=lambda m: m[3])
        self.mask, self.whole = rounded(SIDE, SIDE * .15), rounded(SIDE + 2 * EDGE, SIDE * .165)

    def screen(self, t):
        k, o = SIDE * OVER / 480, min(len(self.blocks) - 1, round(t * 60))
        im, glow = (Image.new('RGB', (SIDE * OVER,) * 2) for _ in 'ab')
        d, g = ImageDraw.Draw(im), ImageDraw.Draw(glow)
        for text, x in (('low', 26), ('high', 454 - cells('high')[1] * 5)):
            for a, b in cells(text)[0]:
                d.rectangle([v * k for v in (x + a * 5, 218 + b * 5, x + a * 5 + 3.6, 218 + b * 5 + 3.6)], fill=WORDS)
        lit = {}
        for when, block, note in self.rings:
            if 0 <= t - when + .001 < RING:
                lit[block] = max(lit.get(block, 0), (1 - (t - when) / RING) ** 1.5 * (1 if note else .7))
        p = self.blocks[o]
        for i in np.argsort(p[:, 2]):
            x, y, z, _ = (float(v) for v in p[i])
            s, on = 820 / (820 - z), lit.get(int(i), 0)
            r, x, y, light = 5.2 * s, 240 + x * s, 240 - y * s, (.75 + (z + 80) / 280) * (1 - .48 * (1 - on))
            for part, right in ((.62, r), (1.15, r - 2.6)):
                c = np.minimum(255, self.colours[i] * light * part)
                c = c + (LIT * (.75 if part < 1 else 1) - c) * min(1, on * 1.3)
                d.rectangle([v * k for v in (x - r, y - r, x + right, y + right)], fill=tuple(int(v) for v in c))
            if on:
                g.rectangle([v * k for v in (x - r - 1, y - r - 1, x + r + 1, y + r + 1)], fill=tuple(int(v * on) for v in LIT))
        small = np.asarray(im.resize((SIDE, SIDE), SMOOTH), float) + np.asarray(glow.resize((SIDE, SIDE), SMOOTH).filter(ImageFilter.GaussianBlur(10)), float) * 1.6
        return Image.fromarray(np.minimum(255, small).astype(np.uint8))

    def device(self, t):
        turn, shaken = self.turns[min(len(self.turns) - 1, round(t * 60))]
        dev = Image.new('RGB', (SIDE + 2 * EDGE,) * 2, (35, 39, 31))
        dev.paste(self.screen(t), (EDGE, EDGE), self.mask)
        dev = dev.convert('RGBA')
        dev.putalpha(self.whole)
        dev = dev.rotate(-turn, Image.Resampling.BICUBIC, expand=True)
        f = Image.new('RGB', (W, H), LCD)
        x, y = round(MIDDLE[0] + shaken * 14 - dev.width / 2), round(MIDDLE[1] - shaken * 7 - dev.height / 2)
        f.paste(SHADE, (x + 12, y + 12), dev.getchannel('A'))
        f.paste(dev, (x, y), dev)
        return f

    def strip(self, f, t, round_again=True):
        d = ImageDraw.Draw(f)
        for n in range(5):
            y = round(TOP + (FOOT - TOP) * n / 4)
            d.rectangle((0, y, NOW, y + 1), fill=SHADE)
        d.rectangle((NOW, TOP - 12, NOW + 2, FOOT + 12), fill=INK)
        for when, y, side, note in self.marks:
            for again in (0, 1) if round_again else (0,):           # in the loop, the last time round is still going past
                age = t - when + again * END
                x = NOW - age * SPEED
                if age < -.001 or x < -20:
                    continue
                new = max(0., min(1., 1 - age / RING))
                s = side * (1 + .5 * new * new)
                colour = tuple(round(a + (b - a) * new) for a, b in zip(INK if note else BEAD, LIT))
                box = (round(x - s), round(y - s / 2), round(x), round(y + s / 2))
                if note:
                    d.rectangle((box[0] - 2, box[1] - 2, box[2] + 2, box[3] + 2), fill=INK if new > .1 else LCD)
                d.rectangle(box, fill=colour)
        for text, y in (('high', TOP - 4), ('low', FOOT - 22)):
            for a, b in cells(text)[0]:
                d.rectangle((NOW + 16 + a * 3, y + b * 3, NOW + 18 + a * 3, y + b * 3 + 2), fill=INK)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    s, out = Score(sys.argv[1]), sys.argv[2]
    if out.endswith('.png'):
        f = s.device(STILL)
        s.strip(f, STILL)
        f.putalpha(card())
        f.save(out)
    elif out.endswith('.webp'):
        frames = melted((s.device(n / FPS) for n in range(round(END * FPS))), round(FADE * FPS))
        for n, f in enumerate(frames):              # after the melting: the strip goes round without a join
            s.strip(f, n / FPS)
        first = round(STILL * FPS)                  # it opens on the still, so that it says something before it has loaded
        webp(frames[first:] + frames[:first], out, FPS, QUALITY)
    else:
        write = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', '60', '-i', '-',
                                  '-i', str(s.src / 'sound.wav'), '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:v', '+bitexact', '-flags:a', '+bitexact',
                                  '-pix_fmt', 'yuv420p', '-crf', '24', '-preset', 'slow', '-c:a', 'aac', '-b:a', '128k', '-metadata:s', 'encoder=', '-t', str(len(s.blocks) / 60), '-movflags', '+faststart', out], stdin=subprocess.PIPE)
        for n in range(len(s.blocks)):
            f = s.device(n / 60)
            s.strip(f, n / 60, False)
            write.stdin.write(f.tobytes())
        write.stdin.close()
        sys.exit(write.wait())


if __name__ == '__main__':
    main()
