#!/usr/bin/env python3
"""Makes every picture in the README and the guides, and puts the project's name in them.
make.py name                          after editing project.json: the new name everywhere, in words, links and drawings
make.py drawings                      the title and the diagrams (SVG), and the README's catalogue from catalogue.py
make.py loops PACK.pak [NAME ...]     the moving pictures, from the app's own code: films/NAME.txt through tools/preview.sh
make.py film PACK.pak                 the longer film with sound
make.py inside PACK.pak               a frame taken apart (layers.py) and the sound of a pour (score.py), as a loop and as a film
Loops need numpy, Pillow, ffmpeg and img2webp. PACK is the full pack from the releases page: the close-ups are only in there."""
import json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]; ART = ROOT/'docs/pictures'; WORK = ROOT/'build/readme'
CONFIG = json.loads((HERE/'project.json').read_text()); NAME, REPO = CONFIG['name'], CONFIG['repository']
# name: from, to (seconds), the seconds its end melts into its start, and the moment it opens on, which is also the still for people who
# ask for less motion
LOOPS = {'hero': (.4, 17.2, .4, 9.25), 'stroke': (.1, 6.2, .2, 1.5), 'lick': (.1, 9.2, .3, 2.95), 'treat': (.45, 2.3, .15, 1.5), 'sneeze': (.1, 2.7, .3, 1.35), 'belly': (.1, 6.6, .4, 4.2), 'sleep': (.2, 7.4, .2, 4), 'look-at-you': (.1, 6.2, .2, 1.8),
         'hang': (.2, 7.6, .3, 3.2), 'corners': (.1, 8.4, .3, 2.0), 'shake-out': (.25, 4.4, .4, .3), 'gather': (4.1, 8.9, .4, 5.7), 'ragdoll': (.4, 8.6, .3, 2.6), 'push': (.2, 3.6, .4, 1.55)}
SIZE = {'hero': (540, 20, 45, .84)}      # width, frames a second, quality, how much of the width the device fills
SMALL = 360, 20, 50, .86
CUT = {'hero': (3.75, 5.5, 6.5, 7.75)}   # seconds left out, while her blocks lie still and while she waits for the last one

def run(*a, **k): subprocess.run([str(x) for x in a], check=True, **k)
def loop(name, pack, script=None, out=None):
    (start, end, fade, still), (size, fps, q, case) = LOOPS[name], SIZE.get(name, SMALL); src = WORK/name; script = script or HERE/f'films/{name}.txt'; out = out or ART/name
    with open(script) as f: run(ROOT/'tools/preview.sh', pack, src, stdin=f, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    film = [sys.executable, ROOT/'tools/film.py', src]; at = ['--script', script, '--size', size, '--case', case]
    run(*film, f'{out}.webp', *at, '--fps', fps, '--quality', q, '--from', start, '--to', end, '--fade', fade, '--first', still, *(['--cut', *CUT[name]] if name in CUT else []))
    run(*film, WORK/f'{name}.png', *at, '--from', still); run('cwebp', '-quiet', '-q', 82, WORK/f'{name}.png', '-o', f'{out}-still.webp')
    print(f'{name:12} {Path(f"{out}.webp").stat().st_size/1e6:5.2f} MB', flush=True)
def loops(pack, names):
    ART.mkdir(parents=True, exist_ok=True); WORK.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(3) as pool: list(pool.map(lambda n: loop(n, pack), names or LOOPS))
    print(f'{sum(f.stat().st_size for f in ART.glob("*.webp") if "-still" not in f.name)/1e6:.1f} MB of moving pictures')
def film(pack):
    src = WORK/'film'; script = HERE/'films/film.txt'
    with open(script) as f: run(ROOT/'tools/preview.sh', pack, src, stdin=f, stdout=subprocess.DEVNULL)
    run(sys.executable, ROOT/'tools/film.py', src, ROOT/'docs/film.mp4', '--script', script, '--size', 560); print((ROOT/'docs/film.mp4').stat().st_size/1e6, 'MB')
def inside(pack):
    with open(HERE/'films/layers.txt') as f: run(ROOT/'tools/take_apart.sh', pack, WORK/'layers', 6, 13, stdin=f, stderr=subprocess.DEVNULL)
    run(ROOT/'tools/score.sh', WORK/'score'); run(sys.executable, HERE/'score.py', WORK/'score', ROOT/'docs/pour.mp4')
    for name in 'layers', 'score':
        for out in (ART/f'{name}.webp', WORK/f'{name}.png'): run(sys.executable, HERE/f'{name}.py', WORK/name, out)
        run('cwebp', '-quiet', '-q', 82, WORK/f'{name}.png', '-o', ART/f'{name}-still.webp'); print(f'{name:12} {(ART/f"{name}.webp").stat().st_size/1e6:5.2f} MB', flush=True)
def drawings():
    import draw
    ART.mkdir(parents=True, exist_ok=True); draw.all(ART, NAME); import catalogue; catalogue.write(ROOT/'README.md')
def name():
    """The name and the repository the pages carry now are in the README's first line, so nothing has to be remembered."""
    first = (ROOT/'README.md').read_text().split('\n', 1)[0]; was = re.fullmatch(r'<!-- (.+?) \| (\S+) .*-->', first); assert was, 'the first line of README.md should be <!-- NAME | OWNER/REPOSITORY ... -->'
    old, repo = was.groups(); pages = [p for p in subprocess.run(['git', 'ls-files', '-co', '--exclude-standard', '*.md', '*.yml', 'NOTICE'], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split('\n') if p and not p.startswith('firmware/shared')]
    for p in pages:
        p = ROOT/p; text = p.read_text(); new = text.replace(repo, '\0').replace(old, NAME).replace('\0', REPO)
        if new != text: p.write_text(new); print(p.relative_to(ROOT))
    drawings()
if __name__ == '__main__':
    what, *rest = sys.argv[1:] or ['']
    if what == 'loops' and rest: loops(Path(rest[0]).resolve(), rest[1:])
    elif what in ('film', 'inside') and rest: globals()[what](Path(rest[0]).resolve())
    elif what in ('name', 'drawings'): globals()[what]()
    else: sys.exit(__doc__)
