"""The block model and live hairs as the binary items the app reads (docs/contracts.md). model_bin.py OUT_DIR [RENDER_DIR]
With a render folder, the hairs are the ones cut from its coat (hair.bin)."""
import json, math, os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from model import blocks
def load():
    s = open(HERE+'/prototype/data.js').read(); d = json.loads(s[s.index('=')+1:].rstrip().rstrip(';'))['models']['real']
    return d
def blocks_bin(d): return b''.join(struct.pack('<3h', *(round(v*100) for v in p)) for p in d['pivots']) + b''.join(struct.pack('<3b3B', *b) for b in blocks('real'))
def brighten(data, body):
    """White fur is bright strands over dark gaps. A live white hair is a strand, so it takes the bright colour near it, not the average."""
    from PIL import Image, ImageFilter
    im = Image.open(body).convert('RGB').filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.GaussianBlur(2)); out = bytearray(data)
    c, q = math.cos(math.radians(6)), math.sin(math.radians(6))
    for i in range(struct.unpack_from('<H', data)[0]):
        h = struct.unpack_from('<19h', data, 2+i*38)
        if h[15] != 1 or h[14] < 100 or h[16] < 35: continue
        x, y, z = h[6]*.116, (h[7]/100-17.9)*11.6, h[8]*.116; y, z = y*c-z*q, y*q+z*c; k = 826.7/(826.7-z)
        b = im.getpixel((max(0, min(479, int(240+x*k))), max(0, min(479, int(240-y*k)))))
        struct.pack_into('<3h', out, 2+i*38+32, *(max(h[16+j], round(h[16+j]*.12+b[j]*.88), (146, 139, 135)[j]) for j in range(3)))  # shaded hairs, once brushed, catch the light
    return bytes(out)
def hair_bin(d, renders=None):
    """The hairs cut from the coat being packed, if its renderer wrote them."""
    if renders and os.path.exists(f'{renders}/hair.bin'): return brighten(open(f'{renders}/hair.bin', 'rb').read(), f'{renders}/real_body_0_0.png')
    return struct.pack('<H', len(d['hairs'])) + b''.join(struct.pack('<19h', *(round(v*100) for v in h[:12]), *(round(v*1000) for v in h[12:15]), h[15], *h[16:19]) for h in d['hairs'])
if __name__ == '__main__':
    d = load(); o = sys.argv[1]
    for n, b in (('blocks', blocks_bin(d)), ('hair', hair_bin(d, sys.argv[2] if len(sys.argv) > 2 else None))): open(f'{o}/{n}.bin', 'wb').write(b); print(n, len(b), 'bytes')
