#!/usr/bin/env python3
"""Draw mini.pak for test_pack and states.pak or full.pak for behaviour tests without Blender."""
from io import BytesIO
from math import pi, sin
from pathlib import Path
import struct
import sys

from PIL import Image, ImageDraw
from pack import HEAD_MOVES, HEAD_ONLY, LIVE_TAIL, Item, picture, shadow, write_pack


def mini(out):
    body = Image.new('RGBA', (480, 480))
    draw = ImageDraw.Draw(body)
    draw.rectangle((101, 81, 172, 218), (48, 36, 28, 255))
    draw.rectangle((69, 84, 100, 98), (70, 50, 40, 255))
    tilt = body.copy()
    draw = ImageDraw.Draw(tilt)
    draw.rectangle((69, 84, 100, 98), (0, 0, 0, 0))
    draw.ellipse((122, 90, 126, 94), (255, 255, 255, 255))
    tail = Image.new('RGBA', body.size)
    ImageDraw.Draw(tail).ellipse((453, 467, 479, 479), (100, 55, 25, 128))
    tail.putpixel((0, 0), (4, 4, 4, 4))

    renders = {'real_body_0_0': body, 'real_clip_tilt_1': tilt, 'real_tail_-8_0': tail,
               'real_clip_paw_12': body, 'real_hold_back_6': body, 'real_lean_-3_1': body}
    pose = [-1.25, .5, 3.21] + [i * .017 for i in range(-13, 14)]
    joints = {stem: pose for stem in renders if stem.startswith(('real_clip_', 'real_hold_'))}
    items = dict(picture(stem, image, body, joints) for stem, image in renders.items())
    items['shadow'] = shadow(body)
    items['snd/tap'] = Item(b'\x01\x00\xff\xff')
    write_pack(out, items, chip=False)


def glass(body_box):
    """The pictures only the larger pack holds. Drawn, so that pack.py gives them their flags, quality and numbers."""
    def sit(dx=0, dy=0):
        image = Image.new('RGBA', (480, 480))
        x, y, w, h = body_box
        ImageDraw.Draw(image).rectangle((x+dx, y+dy, x+dx+w-1, y+dy+h-1), (48, 36, 28, 255))
        return image

    body = sit()
    renders, joints = {}, {}
    # near_t (visit.h): tongue x, y, half width, half depth, dir, press; two paws of x, y, r, press; breath x, y, r, amount;
    # nose x, y.
    for part, count in dict(come=6, sniff=4, lick=5, look=3, back=6).items():
        for n in range(count):
            stem = f'real_near_{part}_{n}'
            paws = 0 if part == 'come' and n < 3 or part == 'back' and n > 2 else 1000
            renders[stem] = sit(dy=n)
            joints[stem] = [240, 260 - 12*n if part == 'lick' else 250, 34, 26, -1571, 1000 if part == 'lick' else 0,
                            150, 400, 42, paws, 330, 400, 42, paws,
                            240, 230, 60, 600 if part == 'sniff' else 0, 240, 212] + [0]*10
    # Off the glass the tongue's place means nothing, so it can be out of range to show that it is held in.
    joints['real_near_come_0'][:2] = [40000, -40000]
    for part in ('skid', 'climb', 'peek', 'dangle'):
        for n in range(4):
            stem = f'real_hang_{part}_{n}'
            renders[stem] = sit(dx=n)
            joints[stem] = [0, n/10, 0] + [0]*27
    heads = {f'real_watch_{x}_{y}': (x, y) for x in range(-1, 2) for y in range(-1, 2)}
    heads.update({f'real_clip_{mood}_{n}': (n, 0) for mood in ('alert', 'unsure', 'worried', 'droop') for n in range(3)})
    for stem, (x, y) in heads.items():
        image = body.copy()
        at = body_box[0] + 20 + 2*x, body_box[1] + 8 - 2*y
        ImageDraw.Draw(image).ellipse((*at, at[0]+5, at[1]+5), 'white')
        renders[stem] = image
    for n in range(6):
        renders[f'real_clip_shake_{n}'] = sit(dx=n % 2)
    for stem in renders:
        if stem.startswith('real_clip_'):
            joints[stem] = [0]*30
    return dict(picture(stem, image, body, joints) for stem, image in renders.items())


def states(out, full=False):
    data = Path(__file__).resolve().parents[1] / 'firmware/tests/data'
    # A small sample of the real groom keeps room for all the JPEG pairs.
    hair = (data / 'hair.bin').read_bytes()
    items = {'blocks': Item((data / 'blocks.bin').read_bytes()),
             'hair': Item(struct.pack('<H', 256) + hair[2:2+256*38])}
    body = (208, 224, 48, 64)
    head = (208, 224, 48, 32)
    low = (208, 352, 48, 64)
    neutral = (0,) * 30
    mask = Image.new('RGBA', (480, 480))
    ImageDraw.Draw(mask).ellipse((208, 224, 255, 287), 'white')
    items['shadow'] = shadow(mask)

    def jpeg(mode, size, colour):
        buf = BytesIO()
        Image.new(mode, size, colour).save(buf, 'JPEG', optimize=True)
        return buf.getvalue()

    def add(name, box, flags=0, pose=neutral):
        colour = (64, len(items) % 256, 96)
        items[name] = Item(jpeg('RGB', box[2:], colour), jpeg('L', box[2:], 255),
                           box, flags, tuple(pose))

    vertical = range(-2, 3) if full else range(-1, 2)
    for yaw in range(-24, 25, 1 if full else 2):
        for pitch in vertical:
            add(f'body/{yaw}/{pitch}', body, LIVE_TAIL)
        for n in range(2):
            add(f'blink/{yaw}/{n}', head, HEAD_ONLY | LIVE_TAIL)
    for wag in range(-24, 25, 8):
        for yaw in range(-24, 25, 2 if full else 6):
            add(f'tail/{wag}/{yaw}', (384 + 2*wag, 288, 16, 32))
    for side in (range(-7, 8) if full else range(-4, 5)):
        for height in vertical:
            pose = list(neutral)
            pose[6:9] = [-100*height, 90*side, -50*side]
            add(f'lean/{side}/{height}', body, LIVE_TAIL, pose)

    counts = dict(tilt=18, earl=6, earr=6, sneeze=18, treat=16, glance=12,
                  paw=24, spin=32, lie=18, flop=26, rub=12, curl=32)
    held = {'lie': 'lie', 'flop': 'back', 'curl': 'curl'}
    for move, count in counts.items():
        if full:
            count = count * 3 // 2
        for frame in range(count):
            t = frame / (count-1)
            wave = sin(pi*t)
            pose = list(neutral)
            box, flags = body, 0
            if move in HEAD_MOVES:
                box, flags = head, HEAD_ONLY | LIVE_TAIL
                joint = dict(earl=11, earr=14, sneeze=6, treat=6, glance=7).get(move, 8)
                pose[joint] = round(280*wave)
            elif move == 'paw':
                flags = LIVE_TAIL
                pose[18] = round(-950*wave)
            elif move == 'spin':
                pose[4] = round(2000*pi*t) if frame < count-1 else 0
            else:
                u = 1 if move == 'rub' else t
                pose[1] = round(-450*u)
                pose[3] = round(850*u)
                if move in ('flop', 'rub'):
                    pose[5] = round(pi*1000*u)
                    pose[24] = round(650*wave) if move == 'rub' else 0
                if move == 'curl':
                    pose[7] = round(900*u)
                box = (208, 224 + 16*round(8*u), 48, 64)
            add(f'clip/{move}/{frame}', box, flags, pose)
        if move in held:
            for yaw in range(-24, 25, 2 if full else 6):
                add(f'hold/{held[move]}/{yaw}', low, 0, pose)
    if full:
        items.update(glass(body))
    for sound in 'click0 click1 click2 click3 thump bark sneeze squeak pop crunch'.split():
        items['snd/' + sound] = Item(b'\x01\x00\xff\xff')
    write_pack(out, items, full=full, chip=False)
    assert out.stat().st_size < (800_000 if full else 400_000)


if __name__ == '__main__':
    out = Path(sys.argv[1])
    if out.name in ('states.pak', 'full.pak'):
        states(out, full=out.name == 'full.pak')
    else:
        mini(out)
