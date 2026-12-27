#!/usr/bin/env python3
"""Change a finished artwork pack without the pictures it was made from.
repack.py BASE.pak OUT.pak [--blocks] [--add RENDER_DIR] [--sounds DIR] [--drop PREFIX ...] [--quality Q]
--blocks    her block model again, from design/model.py: no Blender needed
--add       pictures named as pack.py wants them (real_clip_yawn_0.png), with their joints.json, added or replaced
--sounds    16 kHz mono WAV files, as snd/<name>
--drop      leave out every item whose name starts with this
--quality   save every picture again as a JPEG of this quality: smaller, and a little worse"""
import argparse
import json
import sys
from io import BytesIO
from pathlib import Path

from PIL import Image

import pack
from pack import ENTRY, HEADER, Item, model_bin


def read(path):
    data = path.read_bytes()
    pack.check_pack(memoryview(data))
    items, fps = {}, 20
    for i in range(HEADER.unpack_from(data)[2]):
        name, x, y, w, h, rgb, rgb_n, alpha, alpha_n, *rest = ENTRY.unpack_from(data, HEADER.size + i * ENTRY.size)
        name, joints, (flags, posed, rate) = name.rstrip(b'\0').decode(), rest[:30], rest[30:]
        if name.startswith('clip/') and rate:
            fps = rate
        items[name] = Item(data[rgb:rgb + rgb_n], data[alpha:alpha + alpha_n], (x, y, w, h), flags, tuple(joints) if posed else ())
    return items, fps


def smaller(item, quality):
    if item.flags & pack.RAW:
        return item
    def again(jpeg):
        return pack.jpeg(Image.open(BytesIO(jpeg)), quality)
    return Item(again(item.rgb), again(item.alpha), item.box, item.flags, item.joints)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('base', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--blocks', action='store_true')
    parser.add_argument('--add', type=Path)
    parser.add_argument('--sounds', type=Path)
    parser.add_argument('--drop', nargs='*', default=[])
    parser.add_argument('--quality', type=int)
    args = parser.parse_args()
    items, fps = read(args.base)
    items = {n: i for n, i in items.items() if not any(n.startswith(d) for d in args.drop)}
    if args.quality:
        items = {n: smaller(i, args.quality) for n, i in items.items()}
    if args.blocks:
        items['blocks'] = Item(model_bin.blocks_bin(model_bin.load()))
    if args.add:
        poses = args.add / 'joints.json'
        joints = json.loads(poses.read_text()) if poses.exists() else {}
        body = args.add / 'real_body_0_0.png'
        body = pack.load_render(body) if body.exists() else None
        for path in sorted(args.add.glob('*.png')):
            name, item = pack.picture(path.stem, pack.load_render(path), body, joints)
            if item.flags & pack.HEAD_ONLY and body is None:
                raise ValueError(f'{name}: a head-only picture needs real_body_0_0.png beside it')
            items[name] = item
        if (args.add / 'hair.bin').exists():      # the hairs that move under a finger, cut from the same coat
            items['hair'] = Item(model_bin.hair_bin(model_bin.load(), args.add))
    if args.sounds:
        for path in sorted(args.sounds.glob('*.wav')):
            items['snd/' + path.stem] = pack.sound(path)
    full = any(n.startswith(('near/', 'hang/')) for n in items) or fps == 30
    pack.write_pack(args.out, items, full=full, clip_fps=fps)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(str(error))
