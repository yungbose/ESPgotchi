"""Packs the shared model, sprite, live hairs and rendered frames for the prototype."""
import base64, glob, json, math, os, sys
from PIL import Image, ImageFilter
from model import MODELS, blocks
SRC = {'toy': 'r', 'real': 'r3'}
os.chdir(os.path.dirname(os.path.abspath(__file__))); os.makedirs('.work/f', exist_ok=True); D = {'sprite': open('sprite.txt').read().split(), 'models': {}}
for n, m in MODELS.items():
    ex, ey = m['ear']; t = m['tail'][0]
    piv = [[0, 11, 0], list(m['neck']), [ex+.3, ey+1.3, 0], [-ex-.3, ey+1.3, 0], [t[1]-1.2, t[2]-.6, t[3]], [2.4, 9, 3.2], [-2.4, 9, 3.2], [4.2, 4.4, -1], [-4.2, 4.4, -1]]
    H = json.load(open(f'.work/{SRC[n]}/{n}.strands.json')); im = Image.open(f'.work/{SRC[n]}/{n}_body_0.png').convert('RGBA'); sm = im.filter(ImageFilter.GaussianBlur(1.6)); al = im.getchannel('A')
    ex_, ey_, ez_, er_ = m['eye']; nk = m['neck'][1]
    def keep(i, h):
        """No live hair over the eyes, nose or mouth; thin out the short, dense face coat."""
        x, y, z = h[:3]
        if math.dist((abs(x), y, z), (ex_, ey_, ez_)) < er_+1.5 or (nk-1.2 < y < 20.8 and z > 1.2 and abs(x) < 5 and h[15] != 2): return False
        return not (n == 'real' and y > nk+.8 and h[15] != 2 and i % 3)
    H = [h for i, h in enumerate(H) if keep(i, h)]
    for h in H:  # each live hair takes the rendered colour at its middle, so it blends in when it starts to move
        x, y, z = h[6]*11.6, (h[7]-17.9)*11.6, h[8]*11.6; c, q = math.cos(math.radians(6)), math.sin(math.radians(6)); y, z = y*c-z*q, y*q+z*c; k = 826.7/(826.7-z); u, v = int(240+x*k), int(240-y*k)
        vis = h[14] > .1 and 0 <= u < 480 and 0 <= v < 480 and al.getpixel((u, v)) > 200; p = sm.getpixel((u, v)) if vis else ((26, 22, 24), (190, 180, 172), (34, 25, 22))[h[15]]; h += [int(e) for e in p[:3]]
    D['models'][n] = dict(blocks=blocks(n), pivots=piv, hairs=H)
open('prototype/data.js', 'w').write('const DATA='+json.dumps(D, separators=(',', ':'))+';\n')
def pack(f):
    b = os.path.basename(f)[:-4]; o = f'.work/f/{b}.webp'
    if os.path.exists(o) and os.path.getmtime(o) > os.path.getmtime(f): return 0  # unchanged
    i = Image.open(f); i.save(o, quality=86, method=4)
    if b.endswith('body_0'):
        a = i.getchannel('A').resize((120, 120)).filter(ImageFilter.GaussianBlur(3.2)); s = Image.new('RGBA', (120, 120), (16, 22, 10, 0)); s.putalpha(a); s.save(f".work/f/{b.split('_')[0]}_shadow.webp", quality=80)
    return 1
if '--data' not in sys.argv:
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(4) as e: print(sum(e.map(pack, glob.glob('.work/r/toy_*.png')+glob.glob('.work/r2/toy_*.png')+glob.glob('.work/r3/*.png'))), 'frames packed')
fr = {os.path.basename(f)[:-5]: 'data:image/webp;base64,'+base64.b64encode(open(f, 'rb').read()).decode() for f in sorted(glob.glob('.work/f/*.webp'))}
open('prototype/frames.js', 'w').write('const FRAMES='+json.dumps(fr, indent=0)+';\n'); print(len(fr), 'images,', round(os.path.getsize('prototype/frames.js')/1e3), 'KB')
print(round(os.path.getsize('prototype/data.js')/1e3), 'KB data')
