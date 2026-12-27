#!/usr/bin/env python3
"""Turn a preview into a film of the device in a hand: the picture turns and shakes as the device did, so down stays down.

film.py PREVIEW_DIR OUT.mp4|OUT.webp|OUT.png [--script FILE] [--size 720] [--fps 60] [--from S] [--to S] [--fade S] [--first S] [--cut A B ...] [--case C] [--quality Q]

PREVIEW_DIR is what tools/preview.sh made. The screen is the app's own picture, untouched. Drawn around it: the device's body,
a translucent fingertip exactly where the app was touched, and a caption from "# say SECONDS WORDS" lines in the script.
A shake moves the drawn device less than it moved the hand, to keep it in the picture. --fade melts the end into the start, for
a loop, and --first begins the loop at that moment, so that it says something before it has loaded. --cut leaves out the seconds from
A to B, and there can be several pairs. --case is how much of the width the device fills. A .png is the one frame at --from. Needs numpy, Pillow and ffmpeg, and img2webp (Google's webp tools) for .webp."""
import argparse
import math
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent / 'readme'))
from pixels import TALL, cells

LCD, SHADE, INK = (166, 180, 140), (143, 156, 118), (38, 46, 26)    # her LCD, a shadow on it, a dark pixel
BODY, RIM = (9, 9, 11), (62, 62, 68)
CASE = .80          # the device's width at rest, as a part of the picture's; it steps back a little as it turns, to stay in
FLOOR = 1.13        # the picture's height, as a part of its width, when there is a caption
TIP = .078          # a fingertip's radius, as a part of the screen's width
SMOOTH = Image.Resampling.LANCZOS


def rounded(size, radius, inset=0, over=4):
    im = Image.new('L', (size * over,) * 2)
    far = (size - inset) * over - 1
    ImageDraw.Draw(im).rounded_rectangle((inset * over, inset * over, far, far), radius * over, 255)
    return im.resize((size, size), SMOOTH)


def ease(t):
    t = max(0., min(1., t))
    return t * t * (3 - 2 * t)


class Hand:
    """What moved the device and touched it, a row for every sixtieth of a second: hand.txt, written by preview.c."""
    def __init__(self, path):
        rows = np.array([[float(v) for v in line.split()] for line in open(path)])
        self.slope, self.push, self.down, self.at, self.turn = rows[:, 0], rows[:, 1:3], rows[:, 3] > 0, rows[:, 4:6], rows[:, 7]
        # How far the hand carried the device, in screen widths of about 3 cm: its push added up twice, letting go of slow drift.
        v, x, self.moved = np.zeros(2), np.zeros(2), []
        for push in self.push:
            v = v * .90 + push * 9.81 / 60
            x = x * .90 + v / 60
            self.moved.append(x / .03)
        self.touches, start = [], None
        for i, on in enumerate([*self.down, False]):
            if on and start is None:
                start = i
            elif not on and start is not None:
                self.touches.append((start, i - 1))
                start = None

    def tips(self, i):
        """The fingertips to draw at row i: (where, size, strength, trail, hold 0..1, pulse 0..1 or None)."""
        out = []
        for a, b in self.touches:
            if not a - 9 <= i <= b + 14:
                continue
            k = max(a, min(b, i))
            coming, going = ease((i - a + 9) / 9), ease((i - b) / 9)
            still = k - a
            while still and np.abs(self.at[max(a, k - still):k + 1] - self.at[k]).max() > 6:
                still -= 1
            whole = np.abs(self.at[a:b + 1] - self.at[a]).max() <= 6 and b - a > 40        # a hold, not a tap or a stroke
            hold = still / 60 / 1.1 if whole else 0
            trail = [tuple(self.at[j - 1] + (self.at[j] - self.at[j - 1]) * q) for j in range(max(a, k - 17) + 1, k + 1) for q in (.25, .5, .75, 1)]
            pulse = (i - a) / 24 if 0 <= i - a < 24 else None
            size = 1.5 - .5 * coming + .25 * going - .1 * min(1, hold)
            out.append((self.at[k], size, coming * (1 - going), trail, min(1, hold), pulse))
        return out


class Film:
    def __init__(self, src, size, script=None):
        self.src, self.size = Path(src), size
        self.hand = Hand(self.src / 'hand.txt')
        said = re.findall(r'^# say (\S+) (.*)$', Path(script).read_text(), re.M) if script else []
        self.says = [(float(a), b.strip()) for a, b in said]
        self.w, self.h = size, round(size * (FLOOR if said else 1) / 2) * 2
        c = self.case = round(size * CASE)
        self.edge = round(c * .032)
        self.inner = c - 2 * self.edge
        self.mask, self.glass = rounded(c, c * .17), rounded(self.inner, self.inner * .125)
        self.body = Image.new('RGB', (c, c), RIM)
        self.body.paste(BODY, (0, 0), rounded(c, c * .162, max(1, c // 200)))
        half, corner = self.w // 2, rounded(self.w, size * .05)
        self.card = Image.new('L', (self.w, self.h), 255)
        self.card.paste(corner.crop((0, 0, self.w, half)), (0, 0))
        self.card.paste(corner.crop((0, self.w - half, self.w, self.w)), (0, self.h - half))
        self.roll = self.hand.slope[0]

    def caption(self, f, t):
        said = [b for a, b in self.says if a <= t]
        if not said or not said[-1]:
            return
        k = max(2, min(self.size // 80, *(int(self.w * .92 / cells(b)[1]) for _, b in self.says if b)))    # one size for the whole film
        on, wide = cells(said[-1])
        x0, y0, d = (self.w - wide * k) // 2, self.h - round(self.size * .02) - TALL * k, ImageDraw.Draw(f)
        for lift, colour in ((k // 2, SHADE), (0, INK)):
            for x, y in on:
                a, b = x0 + x * k + lift, y0 + y * k + lift
                d.rectangle((a, b, a + k - 2, b + k - 2), fill=colour)

    def finger(self, dev, i):
        over, k = 2, self.inner / 480
        for at, size, strength, trail, hold, pulse in self.hand.tips(i):
            r = self.inner * TIP * size
            layer = Image.new('RGBA', (self.case * over,) * 2, (255, 255, 255, 0))
            d = ImageDraw.Draw(layer)
            place = lambda p: ((self.edge + p[0] * k) * over, (self.edge + p[1] * k) * over)

            def disc(p, r, fill=None, line=None, width=0):
                x, y = place(p)
                d.ellipse((x - r * over, y - r * over, x + r * over, y + r * over), fill, line, max(1, round(width * over)))
            for n, p in enumerate(trail[:-1]):
                disc(p, r * (.25 + .65 * n / len(trail)), (255, 255, 255, 60))
            disc(at, r * 1.07, None, (0, 0, 0, 90), r * .10)                    # so that it shows on white fur too
            disc(at, r, (255, 255, 255, 118), (255, 255, 255, 245), r * .11)
            if hold:
                x, y = place(at)
                q = r * 1.42 * over
                d.arc((x - q, y - q, x + q, y + q), -90, -90 + 360 * hold, (255, 255, 255, 240), max(2, round(r * .2 * over)))
            if pulse is not None:
                disc(at, r * (1 + 1.1 * ease(pulse)), None, (255, 255, 255, int(230 * (1 - pulse))), r * .13)
            layer.putalpha(layer.getchannel('A').point(lambda v: int(v * strength)))
            dev.alpha_composite(layer.resize((self.case,) * 2, SMOOTH))

    def follow(self, i):
        slope = self.hand.slope[i]
        self.roll += (slope - self.roll) * .5

    def frame(self, i, screen):
        self.follow(i)
        a, w, c = math.radians(self.roll), self.w, self.case
        dev = self.body.copy()
        dev.paste(screen.resize((self.inner,) * 2, SMOOTH), (self.edge,) * 2, self.glass)
        dev = dev.convert('RGBA')
        dev.putalpha(self.mask)
        self.finger(dev, i)
        reach = abs(math.cos(a)) + abs(math.sin(a))
        across = c * (reach - .34 * (reach - 1))                    # how wide it is, turned, corners and all
        small = min(1., .95 * w / across)
        turned = math.cos(math.radians(self.hand.turn[i] * 1.6))    # to the left or right: narrower, a little more than it would be
        if small < 1 or turned < 1:
            dev = dev.resize((round(c * small * turned), round(c * small)), SMOOTH)
        if abs(self.roll) > .05:                                    # things fall to the right of the screen: it has turned clockwise
            dev = dev.rotate(-self.roll, Image.Resampling.BICUBIC, expand=True)
        far = max(.012 * w, (w - across * small) / 2 - .02 * w)     # a shake never carries it out of the picture
        hold = lambda v: far * math.tanh(v / far)
        sx, sy = self.hand.moved[i] * c * .33
        cx = w / 2 + hold(sx * math.cos(a) + sy * math.sin(a))
        cy = w / 2 - .008 * w - hold(sy * math.cos(a) - sx * math.sin(a))
        x, y, o = round(cx - dev.width / 2), round(cy - dev.height / 2), round(w * .018)
        f = Image.new('RGB', (self.w, self.h), LCD)
        f.paste(SHADE, (x + o, y + o), dev.getchannel('A').point(lambda v: 255 if v > 127 else 0))
        f.paste(dev, (x, y), dev)
        self.caption(f, i / 60)
        return f

    def frames(self, fps=60, start=0., end=None):
        read = subprocess.Popen(['ffmpeg', '-loglevel', 'error', '-i', str(self.src / 'preview.mp4'), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        due = start * 60
        for i in range(len(self.hand.slope)):
            raw = read.stdout.read(480 * 480 * 3)
            if len(raw) < 480 * 480 * 3 or (end and i >= end * 60):
                break
            if i >= due - .01:
                due += 60 / fps
                yield self.frame(i, Image.frombytes('RGB', (480, 480), raw))
            else:
                self.follow(i)
        read.kill()


def melted(frames, count):
    """The last few frames melt into the first."""
    frames = list(frames)
    for n in range(count):
        k = len(frames) - count + n
        frames[k] = Image.blend(frames[k], frames[0], ease((n + 1) / (count + 1)))
    return frames


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('src')
    p.add_argument('out')
    p.add_argument('--script')
    p.add_argument('--size', type=int, default=720)
    p.add_argument('--fps', type=float, default=60)
    p.add_argument('--from', dest='start', type=float, default=0)
    p.add_argument('--to', type=float)
    p.add_argument('--fade', type=float, default=0)
    p.add_argument('--first', type=float)
    p.add_argument('--cut', type=float, nargs='*', default=[])
    p.add_argument('--case', type=float)
    p.add_argument('--quality', type=int, default=60)
    a = p.parse_args()
    global CASE
    CASE = a.case or CASE
    film = Film(a.src, a.size, a.script)
    frames = film.frames(a.fps, a.start, a.to)
    if a.cut:
        cuts = [[round((t - a.start) * a.fps) for t in pair] for pair in zip(a.cut[::2], a.cut[1::2])]
        frames = [f for i, f in enumerate(frames) if not any(first <= i < last for first, last in cuts)]
    if a.fade:
        frames = melted(frames, round(a.fade * a.fps))
    if a.first:
        frames = list(frames)
        gone = sum(b - c for c, b in zip(a.cut[::2], a.cut[1::2]) if a.first > b)
        n = round((a.first - gone - a.start) * a.fps) % len(frames)
        frames = frames[n:] + frames[:n]
    if a.out.endswith('.png'):
        f = next(iter(frames))
        f.putalpha(film.card)
        f.save(a.out, optimize=True)
    elif a.out.endswith('.webp'):
        with tempfile.TemporaryDirectory() as d:
            names = []
            for i, f in enumerate(frames):
                f.putalpha(film.card)
                names.append(f'{d}/{i:05}.png')
                f.save(names[-1], compress_level=1)
            subprocess.run(['img2webp', '-loop', '0', '-lossy', '-q', str(a.quality), '-m', '4', '-d', str(round(1000 / a.fps)), *names, '-o', a.out],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else:
        sound = Path(a.src) / 'sound.wav'
        heard = ['-ss', str(a.start), '-i', str(sound), '-c:a', 'aac', '-b:a', '128k', '-shortest'] if sound.exists() else []
        write = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{film.w}x{film.h}', '-r', str(a.fps), '-i', '-',
                                  *heard, '-pix_fmt', 'yuv420p', '-crf', '22', '-movflags', '+faststart', a.out], stdin=subprocess.PIPE)
        for f in frames:
            write.stdin.write(f.tobytes())
        write.stdin.close()
        write.wait()


if __name__ == '__main__':
    main()
