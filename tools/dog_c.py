#!/usr/bin/env python3
"""Give the app a dog's pixels and block colours: dog_c.py [NAME]     (lebu if none is given; cards are in design/dogs)
Rewrites design/sprite.txt from dogs/NAME.txt, sprite.inc from that, and one palette each in ragdoll.c and spill.c, from the card."""
import os
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / 'firmware/components/lebu_core/src'
name = sys.argv[1] if len(sys.argv) > 1 else 'lebu'
os.environ['DOG'] = name
sys.path.insert(0, str(ROOT / 'design'))
from model import dog


def change(path, pattern, new):
    text = path.read_text()
    out, n = re.subn(pattern, lambda _: new, text, flags=re.S)
    if n != 1:
        sys.exit(f'{path}: the palette is not where it was')
    path.write_text(out)


sprite = ROOT / f'design/dogs/{name}.txt'
if not sprite.exists():
    sys.exit(f'{sprite} is missing: her pixels, 36 wide and 31 high, dots and hashes')
shutil.copyfile(sprite, ROOT / 'design/sprite.txt')
import sprite_c     # writes sprite.inc

coat = ['{%d,%d,%d}' % c for c in dog.BLOCKS]
change(CORE / 'ragdoll.c', r'static const rgb_t coat\[\] = \{.*?\};', 'static const rgb_t coat[] = {' + ', '.join(coat[:4]) + ',\n                             ' + ', '.join(coat[4:]) + '};')
loose = ['(rgb_t){%d, %d, %d}' % c for c in dog.LOOSE]
change(CORE / 'spill.c', r'return h < 104 \? .*?;', f'return h < 104 ? {loose[0]} : h < 136 ? {loose[1]} : h < 200 ? {loose[2]} : {loose[3]};')
print(f'the app is {dog.NAME} now: {sum(r.count("#") for r in sprite.read_text().split())} pixels')
