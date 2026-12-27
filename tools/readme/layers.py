#!/usr/bin/env python3
"""One frame of the app, taken apart: the device turns, the layers it was made of come out one by one, move for a while, and close up again.

layers.py DIR OUT.webp|OUT.png      DIR is what tools/take_apart.sh made. A .png is the moment when it is widest open.

Every layer is the app's own drawing. Added here: the device, the fingertip, a pane round each layer, something dark behind
the slime, which is nearly clear, and the labels. While it is apart it plays at half speed. Needs numpy, Pillow and img2webp."""
import math
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import film
from film import BODY, INK, LCD, RIM, SHADE, SMOOTH, ease, melted, rounded
from pixels import TALL, cells

W, H, FPS, QUALITY = 720, 800, 20, 52
FIRST = 6.0                             # the app's time at the first frame in DIR
START, OPEN, WIDE, CLOSE, SHUT, END = 6.75, .75, 1.9, 5.45, 6.5, 7.2     # START is the app's time; the others are the picture's, from its beginning
TURN, TIP, GAP = math.radians(-45), math.radians(14), .27        # how far it turns and tips, and from one layer to the next, in device widths
FLAT, APART = 600, 332                  # the device's width closed and open
AT = (W / 2, 392), (330, 392)           # its middle, closed and open
LCD_, SHADOW, TAIL, HER, HAIR, SLIME, HEARTS, FRAME = range(8)
LABELS = [('The LCD', 'drawn live'), ('Her shadow', 'drawn live'), ('Her tail', 'rendered ahead'), ('Her body', 'rendered ahead'),
          ('Moving hair', 'drawn live'), ('Slime', 'drawn live'), ('Your finger', '')]
STILL = 2.2
PALE = (74, 87, 55)
CASE = 600                              # the device, as drawn before it is turned


def played(t):
    """The app's time at the picture's time t: half speed while it is apart."""
    slow = lambda s: s - .5 * sum(min(max(s - a, 0), b - a) for a, b in ((OPEN + .5, CLOSE + .5),))
    return START + slow(t)


def spread(t):
    return ease((t - OPEN) / (WIDE - OPEN)) * (1 - ease((t - CLOSE) / (SHUT - CLOSE)))


class Apart:
    def __init__(self, src):
        self.pics = np.memmap(Path(src) / 'layers.rgba', np.uint8, 'r').reshape(-1, 8, 480, 480, 4)
        film.CASE = CASE / W
        f = self.film = film.Film.__new__(film.Film)
        f.hand, f.size, f.case = film.Hand(Path(src) / 'hand.txt'), W, CASE
        f.edge = round(CASE * .032)
        f.inner = CASE - 2 * f.edge
        self.mask, self.glass = rounded(CASE, CASE * .17), rounded(f.inner, f.inner * .125)
        body = Image.new('RGB', (CASE, CASE), RIM)
        body.paste(BODY, (0, 0), rounded(CASE, CASE * .162, 3))
        self.body = body.convert('RGBA')
        self.body.putalpha(self.mask)
        self.side = Image.new('RGBA', (CASE, CASE), (30, 30, 34, 255))
        self.side.putalpha(self.mask)
        self.under = Image.new('RGBA', (CASE, CASE), (*SHADE, 255))
        self.under.putalpha(self.mask)

    def on_device(self, pic):
        """A 480 x 480 layer, where the screen is."""
        f, out = self.film, Image.new('RGBA', (CASE, CASE))
        pic = Image.fromarray(np.array(pic)).resize((f.inner,) * 2, SMOOTH)
        pic.putalpha(Image.fromarray(np.minimum(np.array(pic)[..., 3], np.array(self.glass))))
        out.paste(pic, (f.edge,) * 2)
        return out

    def pane(self, strength):
        f, over = self.film, 2
        im = Image.new('RGBA', (CASE * over,) * 2)
        a, b = f.edge * over, (CASE - f.edge) * over - 1
        ImageDraw.Draw(im).rounded_rectangle((a, a, b, b), f.inner * .125 * over, (226, 236, 200, int(26 * strength)), (*INK, int(140 * strength)), 3 * over)
        return im.resize((CASE, CASE), SMOOTH)

    def quad(self, z, o, sway):
        """Where the corners of a layer z device widths in front of the middle come out."""
        turn, tip = (TURN + sway) * o, TIP * o
        size, (x0, y0) = FLAT + (APART - FLAT) * o, (AT[0][i] + (AT[1][i] - AT[0][i]) * o for i in (0, 1))
        out = []
        for u, v in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)):
            x, y, d = u * math.cos(turn) + z * math.sin(turn), v, z * math.cos(turn) - u * math.sin(turn)
            y, d = y * math.cos(tip) + d * math.sin(tip), d * math.cos(tip) - y * math.sin(tip)
            k = 5.2 / (5.2 - d)
            out.append((x0 + x * k * size, y0 + (y * k + z * .55 * o) * size))
        return out

    def lay(self, to, im, quad):
        rows, want = [], []
        for (x, y), (u, v) in zip(quad, ((0, 0), (CASE, 0), (CASE, CASE), (0, CASE))):
            rows += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
            want += [u, v]
        to.alpha_composite(im.transform((W, H), Image.Transform.PERSPECTIVE, np.linalg.solve(np.array(rows, float), want), Image.Resampling.BICUBIC))

    def words(self, d, x, y, text, colour, k=3, right=False):
        on, wide = cells(text)
        x -= wide * k if right else 0
        for a, b in on:
            d.rectangle((x + a * k, y + b * k, x + a * k + k - 1, y + b * k + k - 1), fill=colour)

    def frame(self, t):
        o, i = spread(t), min(len(self.film.hand.slope) - 1, round(played(t) * 60))
        pics = self.pics[min(len(self.pics) - 1, i - round(FIRST * 60))]
        sway = math.radians(3.5) * math.sin((t - WIDE) / (CLOSE - WIDE) * math.pi * 2)
        f = Image.new('RGBA', (W, H), (*LCD, 255))
        zs = [(n - 3) * GAP * o for n in range(7)]
        base = self.quad(zs[0], o, sway)
        off = 10 + 14 * o
        self.lay(f, self.under, [(x + off, y + off) for x, y in self.quad(zs[0] - .07 * o, o, sway)])
        for n in range(12, 0, -1):
            if o > .01:
                self.lay(f, self.side, self.quad(zs[0] - .006 * n * o, o, sway))
        self.lay(f, self.body, base)
        finger = Image.new('RGBA', (CASE, CASE))
        self.film.finger(finger, i)
        if o < .02:
            whole = self.body.copy()
            whole.alpha_composite(self.on_device(pics[FRAME]))
            self.lay(f, whole, base)
            self.lay(f, finger, base)
        else:
            seen = ease(o * 1.4)
            for n, z in enumerate(zs):
                q = self.quad(z, o, sway)
                im = self.pane(seen) if n else Image.new('RGBA', (CASE, CASE))
                if n == SLIME:              # it is nearly clear: something dark behind it, so that it shows
                    a = self.on_device(pics[n]).getchannel('A').point(lambda v: min(255, v * 5)).filter(ImageFilter.GaussianBlur(1.5))
                    dark = Image.new('RGBA', a.size, (16, 24, 20, 255))
                    dark.putalpha(a.point(lambda v: int(v * .94 * seen)))
                    im.alpha_composite(dark)
                if n < 6:
                    im.alpha_composite(self.on_device(pics[n]))
                if n == 4:
                    im.alpha_composite(self.on_device(pics[HEARTS]))
                if n == 6:
                    im.alpha_composite(finger)
                self.lay(f, im, q)
        said = ease((o - .72) / .28)
        if said > 0:
            layer = Image.new('RGBA', (W, H))
            d = ImageDraw.Draw(layer)
            for n, (what, how) in enumerate(LABELS):
                q = self.quad(zs[n], 1, 0)
                back = n < 3
                if back:
                    x, y = q[0][0] + 8, q[0][1] + 34
                    self.words(d, x - 26, y - 14, what, INK, right=True)
                    self.words(d, x - 26, y + 14, how, PALE, right=True)
                    d.rectangle((x - 18, y - 3, x + 4, y - 1), fill=INK)
                else:
                    x, y = q[2][0] - 8, q[2][1] - 34
                    self.words(d, x + 22, y - 14, what, INK)
                    self.words(d, x + 22, y + 14, how, PALE)
                    d.rectangle((x - 4, y - 3, x + 16, y - 1), fill=INK)
            layer.putalpha(layer.getchannel('A').point(lambda v: int(v * said)))
            f.alpha_composite(layer)
        return f.convert('RGB')


def card():
    c = Image.new('L', (W * 2, H * 2))
    ImageDraw.Draw(c).rounded_rectangle((0, 0, W * 2 - 1, H * 2 - 1), W * .1, 255)
    return c.resize((W, H), SMOOTH)


def webp(frames, out, fps, quality):
    with tempfile.TemporaryDirectory() as d:
        names = []
        for i, f in enumerate(frames):
            f = f.copy()
            f.putalpha(card())
            names.append(f'{d}/{i:05}.png')
            f.save(names[-1], compress_level=1)
        subprocess.run(['img2webp', '-loop', '0', '-lossy', '-q', str(quality), '-m', '4', '-d', str(round(1000 / fps)), *names, '-o', str(out)],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def _one(job):
    return Apart(job[0]).frame(job[1])


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, out = sys.argv[1:]
    if out.endswith('.png'):
        f = Apart(src).frame(STILL)
        f.putalpha(card())
        f.save(out)
        return
    with ProcessPoolExecutor(6) as pool:
        frames = list(pool.map(_one, [(src, n / FPS) for n in range(round(END * FPS))], chunksize=5))
    webp(melted(frames, round(.4 * FPS)), out, FPS, QUALITY)


if __name__ == '__main__':
    main()
