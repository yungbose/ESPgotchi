#!/usr/bin/env python3
"""The pictures for "your own dog", from the real scripts in design/. Needs Blender.
dogs.py guide                 which photographs to take: docs/pictures/photo-guide.webp
dogs.py poses                 the poses to check, on one invented dog: docs/pictures/dog-poses.webp
dogs.py loop PACK.pak         four dogs, one movement, in the app: docs/pictures/dogs.webp. PACK is the core or full pack, for Lebu
dogs.py first                 an invented dog's first film: docs/pictures/first-film.webp
Renders are kept in build/dogs, so a second run is quick."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT / 'design'), str(ROOT / 'tools'), str(HERE)]
import film
from film import INK, LCD, SHADE, Film, rounded
from pixels import TALL, cells
from sheet import POSES, find_blender

ART, WORK, SMOOTH = ROOT / 'docs/pictures', ROOT / 'build/dogs', Image.Resampling.LANCZOS
INVENTED = 'caramel', 'patch', 'bristle'
TILT = ['body:0:0', 'blink:0:0', 'blink:0:1', *(f'clip:tilt:{f}' for f in range(18)), *(f'tail:{w}:0' for w in range(-24, 25, 8))]


def run(*a, **k):
    subprocess.run([str(x) for x in a], check=True, **k)


def render(dog, jobs, folder, size=960, samples=44):
    out = WORK / folder
    env = dict(os.environ, DOG=dog, SIZE=str(size), BLENDER=find_blender())
    if any(j.startswith('clip') for j in jobs):     # with the poses that blocks need
        run(sys.executable, ROOT / 'design/render_all.py', out, *jobs, '--samples', samples, env=env, stdout=subprocess.DEVNULL)
    else:
        out.mkdir(parents=True, exist_ok=True)
        run(env['BLENDER'], '-b', '--factory-startup', '-P', ROOT / 'design/lebu.py', '--', 'real', out, samples, ','.join(jobs), env=env, stdout=subprocess.DEVNULL)
    return {j: Image.open(out / f"real_{j.replace(':', '_')}.png").convert('RGBA') for j in jobs}


def letters(d, text, x, y, k, colour=INK, centre=True):
    on, wide = cells(text)
    x -= wide * k // 2 if centre else 0
    for a, b in on:
        d.rectangle((x + a * k, y + b * k, x + a * k + k - 2, y + b * k + k - 2), fill=colour)


def finish(card, name, radius=.035, quality=84):
    mask = rounded(max(card.size), card.width * radius)
    half_w, half_h = card.width // 2, card.height // 2
    alpha = Image.new('L', card.size, 255)
    s = mask.width
    for x, y, box in ((0, 0, (0, 0)), (half_w, 0, (s - half_w, 0)), (0, half_h, (0, s - half_h)), (half_w, half_h, (s - half_w, s - half_h))):
        alpha.paste(mask.crop((*box, box[0] + half_w, box[1] + half_h)), (x, y))
    card.putalpha(alpha)
    card.save(ART / name, quality=quality, method=6)
    print(name, (ART / name).stat().st_size)


def guide():
    views = {'front': 0, 'corner L': -40, 'corner R': 40, 'left side': 90, 'right side': -90, 'behind': 180}
    got = render('caramel', [f'body:{y}:0' for y in views.values()] + [f'tail:0:{y}' for y in views.values()] + ['mood:alert'], 'guide')

    def whole(yaw):
        a, b = got[f'tail:0:{yaw}'], got[f'body:{yaw}:0']
        under, over = (b, a) if yaw == 180 else (a, b)
        im = under.copy()
        im.alpha_composite(over)
        return im
    tiles = [('Front', whole(0), None), ('Corner', whole(-40), None), ('Corner', whole(40), None), ('Left side', whole(90), None), ('Right side', whole(-90), None), ('Behind', whole(180), None),
             ('Face, front', whole(0), (118, 105, 362, 349)), ('Face, side', whole(-90), (200, 105, 444, 349)), ('Ears up', got['mood:alert'], (118, 80, 362, 324)),
             ('Front paws', whole(0), (165, 330, 315, 480)), ('Other paws', whole(-90), (200, 350, 330, 480)), ('Tail', whole(180), (70, 200, 330, 460))]
    W, cell, gap, top = 1080, 324, 27, 380
    card = Image.new('RGB', (W, top + 4 * (cell + 78) + 20), LCD)
    d = ImageDraw.Draw(card)
    # how to stand: the camera as high as the eyes, and a good way off
    side = whole(90).resize((330, 330), SMOOTH)
    card.paste(side, (640, 28), side)
    eye, k = 28 + int(330 * 205 / 480), 9
    camera = ['...####....', '###########', '#....#....#', '#...###...#', '#..#####..#', '#...###...#', '#....#....#', '###########']
    for y, row in enumerate(camera):
        for x, c in enumerate(row):
            if c == '#':
                for lift, colour in ((4, SHADE), (0, INK)):
                    a, b = 90 + x * k + lift, eye - 40 + y * k + lift
                    d.rectangle((a, b, a + k - 2, b + k - 2), fill=colour)
    for x in range(210, 690, 24):
        d.rectangle((x, eye - 3, x + 10, eye + 3), fill=INK)
    letters(d, '2 m away, zoomed in', 440, eye - 62, 5)
    letters(d, 'as high as the eyes', 440, eye + 26, 5)
    for i, (label, im, box) in enumerate(tiles):
        x, y = gap + i % 3 * (cell + gap), top + i // 3 * (cell + 78)
        im = (im.crop(box) if box else im.crop((40, 90, 440, 490))).resize((cell, cell), SMOOTH)
        tile = Image.new('RGB', (cell, cell), (150, 164, 125))
        tile.paste(im, (0, 0), im)
        mask = rounded(cell, 34)
        card.paste(SHADE, (x + 7, y + 7), mask)
        card.paste(tile, (x, y), mask)
        letters(d, label, x + cell // 2, y + cell + 16, 5)
    finish(card, 'photo-guide.webp')


def poses():
    got = render('caramel', [j for _, j in POSES], 'poses', size=960, samples=24)
    W, cell, gap = 1080, 252, 14
    card = Image.new('RGB', (W, 3 * (cell + gap) + gap), LCD)
    for i, (_, j) in enumerate(POSES):
        x, y = gap + i % 4 * (cell + gap) + 1, gap + i // 4 * (cell + gap)
        tile = Image.new('RGB', (cell, cell), (150, 164, 125))
        im = got[j].resize((cell, cell), SMOOTH)
        tile.paste(im, (0, 0), im)
        card.paste(tile, (x, y), rounded(cell, 26))
    finish(card, 'dog-poses.webp')


def dog_pack(dog, base):
    render(dog, TILT, dog)
    out = WORK / f'{dog}.pak'
    run(sys.executable, ROOT / 'tools/repack.py', base, out, '--blocks', '--add', WORK / dog, env=dict(os.environ, DOG=dog), stdout=subprocess.DEVNULL)
    return out


def loop(pack):
    from tempfile import TemporaryDirectory
    script = '0 state 3\n0.5 move 1\n3.2 end\n'
    film.CASE = .90         # there are four of them: closer
    films = []
    for dog in ('lebu', *INVENTED):
        p = pack if dog == 'lebu' else dog_pack(dog, pack)
        run(ROOT / 'tools/preview.sh', p, WORK / f'film-{dog}', input=script.encode(), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        films.append(list(Film(WORK / f'film-{dog}', 400).frames(25, .12, 3.1)))
    corner = rounded(800, 34)
    with TemporaryDirectory() as t:
        names = []
        for i in range(min(map(len, films))):
            f = Image.new('RGB', (800, 800))
            for n in range(4):
                f.paste(films[n][i], (n % 2 * 400, n // 2 * 400))
            f.putalpha(corner)
            names.append(f'{t}/{i:04}.png')
            f.save(names[-1], compress_level=1)
        shutil.copy(names[len(names) * 2 // 5], WORK / 'still.png')
        run('img2webp', '-loop', '0', '-lossy', '-q', 60, '-m', 4, '-d', 40, *names, '-o', ART / 'dogs.webp', stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    run('cwebp', '-quiet', '-q', 84, WORK / 'still.png', '-o', ART / 'dogs-still.webp')
    print('dogs.webp', (ART / 'dogs.webp').stat().st_size)


def first():
    """In a copy, because a dog's pixels and block colours are part of the app."""
    pack, copy = dog_pack('caramel', ROOT / 'art/starter.pak'), WORK / 'copy'
    if copy.exists():
        shutil.rmtree(copy)
    for part in ('firmware', 'tools', 'design'):
        shutil.copytree(ROOT / part, copy / part, ignore=shutil.ignore_patterns('build', '.work', '__pycache__', 'prototype', 'approved'))
    run(sys.executable, copy / 'tools/dog_c.py', 'caramel')
    script = ROOT / 'tools/films/your-dog-first.txt'
    with open(script) as f:
        run(copy / 'tools/preview.sh', pack, WORK / 'first', stdin=f, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    run(sys.executable, ROOT / 'tools/film.py', WORK / 'first', ART / 'first-film.webp', '--script', script, '--size', 440, '--fps', 20, '--quality', 52, '--from', .2, '--to', 11.2, '--fade', .4)
    run(sys.executable, ROOT / 'tools/film.py', WORK / 'first', WORK / 'first.png', '--script', script, '--size', 440, '--from', 10)
    run('cwebp', '-quiet', '-q', 84, WORK / 'first.png', '-o', ART / 'first-film-still.webp')
    print('first-film.webp', (ART / 'first-film.webp').stat().st_size)


if __name__ == '__main__':
    what, *rest = sys.argv[1:] or ['']
    if what == 'loop' and rest:
        loop(Path(rest[0]).resolve())
    elif what in ('guide', 'poses', 'first'):
        globals()[what]()
    else:
        sys.exit(__doc__)
