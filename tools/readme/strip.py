#!/usr/bin/env python3
"""A row of screens on her LCD, for the guides: strip.py OUT.webp WIDTH PICTURE.png ...     The pictures are "shot"s from tools/preview.sh."""
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from film import BODY, LCD, SHADE, rounded

out, width, *shots = sys.argv[1:]
width = int(width)
gap = width // 40
size = (width - gap * (len(shots) + 1)) // len(shots)
card = Image.new('RGB', (width, size + 2 * gap + gap // 3), LCD)
mask, glass = rounded(size, size * .16), rounded(size - size // 16, size * .115)
for i, shot in enumerate(shots):
    device = Image.new('RGB', (size, size), BODY)
    device.paste(Image.open(shot).convert('RGB').resize(glass.size, Image.Resampling.LANCZOS), (size // 32, size // 32), glass)
    x = gap + i * (size + gap)
    card.paste(SHADE, (x + gap // 3, gap + gap // 3), mask)
    card.paste(device, (x, gap), mask)
corner = rounded(width, width * .035)
alpha = Image.new('L', card.size, 255)
half = card.height // 2
alpha.paste(corner.crop((0, 0, width, half)), (0, 0))
alpha.paste(corner.crop((0, width - half, width, width)), (0, card.height - half))
card.putalpha(alpha)
card.save(out, quality=84, method=6)
