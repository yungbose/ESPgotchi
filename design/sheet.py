#!/usr/bin/env python3
"""Drafts of a dog on one sheet, to look at beside the photos.
sheet.py NAME OUT.png [--photos DIR] [--poses] [--tilts] [--again]
Plain: from the front, both three-quarter views, both sides, behind, and the face close up. With --photos, the pictures in DIR come first.
--poses: the ones where she touches something, so where proportions matter. --tilts: a head tilt, frame by frame.
NAME is a card in dogs/. Drafts are quick and a little rough: about a minute for a sheet. They are kept in .work/drafts/NAME; --again draws them anew,
which you need after every change to the card. BLENDER says where Blender is."""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps

HERE = Path(__file__).resolve().parent
VIEWS = [('front', 'body:0:0', 'tail:0:0'), ('three-quarter', 'body:-40:0', 'tail:0:-40'), ('three-quarter', 'body:40:0', 'tail:0:40'),
         ('her left side', 'body:90:0', 'tail:0:90'), ('her right side', 'body:-90:0', 'tail:0:-90'), ('behind', 'body:180:0', 'tail:0:180')]
FACES = [('face', 'body:0:0', (120, 90, 360, 330)), ('face, from the side', 'body:-90:0', (190, 90, 430, 330))]
POSES = [('leans into a hand', 'lean:4:0'), ('sneezes: the nose', 'clip:sneeze:9'), ('catches a treat', 'clip:treat:8'), ('lies down', 'hold:lie:0'), ('on her back', 'hold:back:0'), ('curled up', 'hold:curl:0'),
         ('paws on the glass', 'near:come:35'), ('tongue out', 'near:lick:14'), ('tongue on the glass', 'near:lick:20'), ('looks at you', 'near:look:4'), ('peeks over the edge', 'hang:peek:5'), ('claws on the frame', 'hang:dangle:5')]
GROUND, INK, SIZE = (150, 162, 125), (30, 36, 22), 360


def find_blender():
    for b in (os.environ.get('BLENDER'), '/Applications/Blender.app/Contents/MacOS/Blender', shutil.which('blender')):
        if b and os.path.exists(b):
            return b
    sys.exit('sheet: Blender is not here. Get it from blender.org, or set BLENDER to where it is')


def render(name, jobs, again):
    out = HERE / '.work/drafts' / name
    if again and out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)
    path = {j: out / f"real_{j.replace(':', '_')}.png" for j in jobs}
    todo = [j for j in dict.fromkeys(jobs) if not path[j].exists()]
    if todo:
        run = subprocess.run([find_blender(), '-b', '--factory-startup', '-P', str(HERE / 'lebu.py'), '--', 'real', str(out), '16', ','.join(todo)],
                             env=dict(os.environ, DOG=name, SIZE='480'), capture_output=True, text=True)
        if not all(path[j].exists() for j in jobs):
            sys.exit('sheet: Blender stopped.\n' + '\n'.join((run.stdout + run.stderr).splitlines()[-25:]))
    return {j: Image.open(p).convert('RGBA') for j, p in path.items()}


def tile(picture, label):
    t = Image.new('RGB', (SIZE, SIZE + 26), GROUND)
    if picture.mode == 'RGBA':
        picture = picture.resize((SIZE, SIZE), Image.Resampling.LANCZOS)
        t.paste(picture, (0, 0), picture)
    else:
        t.paste(ImageOps.pad(picture, (SIZE, SIZE), color=GROUND), (0, 0))
    ImageDraw.Draw(t).text((8, SIZE + 7), label, fill=INK, font_size=15)
    return t


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('name')
    p.add_argument('out', type=Path)
    p.add_argument('--photos', type=Path)
    p.add_argument('--poses', action='store_true')
    p.add_argument('--tilts', action='store_true')
    p.add_argument('--again', action='store_true')
    a = p.parse_args()
    if not (HERE / f'dogs/{a.name}.py').exists():
        sys.exit(f'sheet: there is no card at design/dogs/{a.name}.py')
    tiles = []
    if a.photos:
        for f in sorted(a.photos.iterdir()):
            if f.suffix.lower() in ('.jpg', '.jpeg', '.png', '.webp'):
                tiles.append(tile(ImageOps.exif_transpose(Image.open(f)).convert('RGB'), 'photo: ' + f.stem))
            elif f.suffix.lower() in ('.heic', '.heif'):
                print(f'{f.name}: save it as a JPEG first')
    if a.poses:
        got = render(a.name, [j for _, j in POSES], a.again)
        tiles += [tile(got[j], label) for label, j in POSES]
    elif a.tilts:
        jobs = [f'clip:tilt:{f}' for f in range(0, 18, 2)]
        got = render(a.name, ['body:0:0', *jobs], a.again)
        tiles += [tile(got[j], j) for j in jobs]
    else:
        got = render(a.name, [j for v in VIEWS for j in v[1:]], a.again)
        for label, body, tail in VIEWS:
            both = [got[tail], got[body]] if abs(int(body.split(':')[1])) <= 90 else [got[body], got[tail]]
            both[0] = both[0].copy()
            both[0].alpha_composite(both[1])
            tiles.append(tile(both[0], label))
        tiles += [tile(got[j].crop(box), label) for label, j, box in FACES]
    across = 4
    sheet = Image.new('RGB', (across * (SIZE + 6), -(-len(tiles) // across) * (SIZE + 32)), INK)
    for i, t in enumerate(tiles):
        sheet.paste(t, (i % across * (SIZE + 6), i // across * (SIZE + 32)))
    a.out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(a.out)
    print(a.out)


if __name__ == '__main__':
    main()
