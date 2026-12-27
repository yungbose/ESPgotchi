#!/usr/bin/env python3
"""Build the flash or NAND artwork pack described in docs/contracts.md."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from io import BytesIO
import json
from pathlib import Path
import struct
import sys
import wave
import zlib

from PIL import Image, ImageChops, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'design'))
import model_bin

HEADER = struct.Struct('<4s5I8x')
ENTRY = struct.Struct('<24s4h4I30hBBBx')
LIMIT = 0xA70000
FULL_LIMIT = 40 << 20
LIVE_TAIL, HEAD_ONLY, RAW = 1, 2, 4
HEAD_MOVES = {'tilt', 'earl', 'earr', 'sneeze', 'treat', 'glance', 'alert', 'unsure', 'worried', 'droop'}
# Colour and transparency quality (QUALITY). Pictures she holds still in get more than ones that pass in a twentieth of a second.
# The chip's decoder also hung on the first tile used for this, 64x64 of flat coat, for 100 ms at every try. This one is
# as big as the frames around it and holds her face and the edge of her head.
UNCHANGED = 128, 64, 352, 224
QUALITY = {'body': (79, 72), 'lean': (76, 70), 'tail': (80, 72), 'hold': (78, 72), 'blink': (85, 76), 'clip': (68, 62),
           'near': (64, 58), 'hang': (68, 62), 'watch': (72, 66)}
CLIPS = 'clip', 'near', 'hang'     # played in turn, so they carry a frame rate


@dataclass
class Item:
    rgb: bytes
    alpha: bytes = b''
    box: tuple = (0, 0, 0, 0)
    flags: int = RAW
    joints: tuple = ()


def crop_box(image, body):
    if body is None:
        mask = image.getchannel('A')
    else:
        # Include removals as well as additions. The body is only drawn outside this box.
        r, g, b, a = ImageChops.difference(image, body).split()
        mask = ImageChops.lighter(ImageChops.lighter(r, g), ImageChops.lighter(b, a))
    bounds = mask.point(lambda v: 255 if v > 4 else 0).getbbox()
    if not bounds:  # An unchanged clip frame still needs a tile, with something in it.
        return UNCHANGED
    x, y, right, bottom = bounds
    x, y, right, bottom = x & ~15, y & ~15, (right + 15) & ~15, (bottom + 15) & ~15
    # At least 64 each way, inside the screen: the chip's decoder hangs on 16x16.
    x, y = min(x, 416), min(y, 416)
    return x, y, max(right, x + 64), max(bottom, y + 64)


def edge_colour(image):
    # Keep the reliable samples (Blender's PNGs hold straight, not premultiplied, colour), then fill
    # gaps from the nearest level of a shrinking pyramid. Pillow weights RGBA resampling by alpha.
    layer = image.copy()
    layer.putalpha(image.getchannel('A').point(lambda a: 255 if a > 24 else 0))
    layers = []
    while layer.size != (1, 1):
        layers.append(layer)
        layer = layer.resize(tuple(max(1, n // 2) for n in layer.size), Image.Resampling.BOX)
        layer.putalpha(layer.getchannel('A').point(lambda a: 255 if a else 0))
    colour = layer.convert('RGB')
    for layer in reversed(layers):
        colour = colour.resize(layer.size, Image.Resampling.BILINEAR)
        colour.paste(layer, mask=layer.getchannel('A'))
    return colour


def jpeg(image, quality):
    buf = BytesIO()
    image.save(buf, 'JPEG', quality=quality, optimize=True, progressive=False,
               subsampling=2 if image.mode == 'RGB' else 0)
    return buf.getvalue()


def picture(stem, image, body, joints, change=0):
    model, group, move, frame = stem.split('_')
    if model != 'real' or group not in QUALITY:
        raise ValueError(f'{stem}: unexpected render name')
    quality, alpha_quality = (q + change for q in QUALITY[group])
    flags = 0
    if group in ('body', 'lean') or (group == 'clip' and move == 'paw'):
        flags = LIVE_TAIL
    elif group in ('blink', 'watch') or (group == 'clip' and move in HEAD_MOVES):
        flags = HEAD_ONLY | LIVE_TAIL

    pose = ()
    if stem in joints:
        values = joints[stem]
        if len(values) != 30:
            raise ValueError(f'{stem}: expected 30 joint values')
        if group == 'near':     # already the integers of near_t (visit.h)
            pose = tuple(max(-32768, min(32767, round(v))) for v in values)
        else:
            pose = tuple(round(v * (100 if i < 3 else 1000)) for i, v in enumerate(values))
    elif group in ('clip', 'hold', 'near', 'hang'):
        raise ValueError(f'{stem}: missing joints')

    box = crop_box(image, body if flags & HEAD_ONLY else None)
    tile = image.crop(box)
    rgb = jpeg(edge_colour(tile), quality)
    alpha = jpeg(tile.getchannel('A'), alpha_quality)
    return f'{group}/{move}/{frame}', Item(rgb, alpha, (box[0], box[1], *tile.size), flags, pose)


def sound(path):
    with wave.open(str(path), 'rb') as f:
        if (f.getframerate(), f.getnchannels(), f.getsampwidth()) != (16000, 1, 2):
            raise ValueError(f'{path}: expected 16 kHz mono 16-bit PCM')
        return Item(f.readframes(f.getnframes()))


def shadow(body):
    soft = body.getchannel('A').resize((120, 120)).filter(ImageFilter.GaussianBlur(3.2))
    # She stands on the screen edge. Fade the part below the LCD, or a hard line shows when she leaps.
    fade = Image.new('L', (1, 120))
    fade.putdata([255 if y < 96 else max(0, 255 - (y - 96) * 12) for y in range(120)])
    return Item(ImageChops.multiply(soft, fade.resize((120, 120))).tobytes())


def directory_crc(data, count):
    return zlib.crc32(data[HEADER.size:HEADER.size + ENTRY.size * count], zlib.crc32(data[:20]))


def check_pack(data):
    magic, version, count, size, crc, directory = HEADER.unpack_from(data)
    if (magic != b'LEBU' or version != 1 or size != len(data) or
            HEADER.size + ENTRY.size * count > size or directory_crc(data, count) != directory or
            zlib.crc32(data[HEADER.size:]) != crc):
        raise ValueError('invalid pack header or checksum')


def write_pack(path, items, listing=False, full=False, chip=True, clip_fps=30):
    """chip: the pictures will be decoded by the chip, not only by the desktop tests.
    clip_fps: of clip/ in a full pack; near/ and hang/ are always 30."""
    data = bytearray(HEADER.size + ENTRY.size * len(items))
    sizes = {'header': HEADER.size}
    for i, (name, item) in enumerate(sorted(items.items())):
        key = name.encode()
        if len(key) > 24:
            raise ValueError(f'{name}: name exceeds 24 bytes')
        if not item.rgb:
            raise ValueError(f'{name}: empty payload')
        if chip and item.alpha and item.box[2] * item.box[3] <= 64 * 64:
            raise ValueError(f'{name}: the chip has hung on a tile this small')
        before = len(data)
        fields = []
        for payload in (item.rgb, item.alpha):
            if payload:
                data.extend(bytes(-len(data) % 64))
                fields.extend((len(data), len(payload)))
                data.extend(payload)
            else:
                fields.extend((0, 0))
        ENTRY.pack_into(data, HEADER.size + i * ENTRY.size, key, *item.box, *fields,
                        *(item.joints or (0,) * 30), item.flags, bool(item.joints),
                        0 if not full or name.split('/')[0] not in CLIPS else clip_fps if name.startswith('clip/') else 30)
        group = name.split('/')[0]
        size = len(data) - before + ENTRY.size
        sizes[group] = sizes.get(group, 0) + size
        if listing:
            x, y, w, h = item.box
            print(f'{name:24} {size:9}  x={x} y={y} {w}x{h} flags={item.flags}')
    view = memoryview(data)
    HEADER.pack_into(data, 0, b'LEBU', 1, len(items), len(data), zlib.crc32(view[HEADER.size:]), 0)
    struct.pack_into('<I', data, 20, directory_crc(view, len(items)))
    print(f'{"group":12} {"bytes":>10}')
    for group, size in sizes.items():
        print(f'{group:12} {size:10}')
    print(f'{"total":12} {len(data):10}')
    limit = FULL_LIMIT if full else LIMIT
    if len(data) > limit:
        raise ValueError(f'pack exceeds {limit} bytes by {len(data) - limit}')
    path.write_bytes(data)
    check_pack(memoryview(path.read_bytes()))


def load_render(path):
    image = Image.open(path)
    if image.mode != 'RGBA' or image.size != (480, 480):
        raise ValueError(f'{path}: expected 480x480 RGBA')
    image.load()
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('render_dir', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--quality', type=int, default=0, help='added to every quality in QUALITY')
    parser.add_argument('--sounds', type=Path)
    parser.add_argument('--full', action='store_true', help='NAND pack, 30 fps clips and a 40 MiB limit')
    parser.add_argument('--clip-fps', type=int, default=30, help='20 for a --full pack made of the core moves')
    parser.add_argument('--list', action='store_true')
    args = parser.parse_args()
    if not args.full and [*args.render_dir.glob('real_near_*.png'), *args.render_dir.glob('real_hang_*.png')]:
        raise ValueError('near and hang pictures only go in the --full pack')
    body = load_render(args.render_dir / 'real_body_0_0.png')
    poses = args.render_dir / 'joints.json'
    joints = json.loads(poses.read_text()) if poses.exists() else {}

    def encode(path):
        # A blink is drawn over the body seen from the same side.
        group, _, rest = path.stem[5:].partition('_')
        under = load_render(args.render_dir / f'real_body_{rest.split("_")[0]}_0.png') if group == 'blink' else body
        return picture(path.stem, load_render(path), under, joints, args.quality)

    with ThreadPoolExecutor() as pool:
        items = dict(pool.map(encode, sorted(args.render_dir.glob('*.png'))))
    model = model_bin.load()
    items.update(hair=Item(model_bin.hair_bin(model, args.render_dir)), blocks=Item(model_bin.blocks_bin(model)),
                 shadow=shadow(body))
    if args.sounds:
        for path in sorted(args.sounds.glob('*.wav')):
            items['snd/' + path.stem] = sound(path)
    write_pack(args.out, items, args.list, args.full, clip_fps=args.clip_fps)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, struct.error, wave.Error) as error:
        sys.exit(str(error))
