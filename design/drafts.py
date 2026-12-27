"""Films and contact sheets of every new move, in .work/drafts. python3 drafts.py [--from RENDER_DIR] [--again] [CLIP ...]
Without --from the pictures are preview.py's; with it, pictures rendered by lebu.py."""
import argparse, os, sys
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import moves, preview, rig
OUT = HERE+'/.work/drafts'
CLIPS = {**{p: (30, [f'near:{p}:{f}' for f in range(n)]) for p, (n, _) in moves.PARTS['near'].items()}, **{p: (30, [f'hang:{p}:{f}' for f in range(n)]) for p, (n, _) in moves.PARTS['hang'].items()},
 **{m: (20, [f'clip:{m}:{f}' for f in range(rig.CLIPS[m][0])]) for m in ('alert', 'unsure', 'worried', 'droop', 'shake')}, 'watch': (12, [f'watch:{x}:{y}' for y, xs in ((0, range(-3, 4)), (1, range(3, -4, -1)), (-1, range(-3, 4))) for x in xs]), 'turn': (30, [f'body:{y}:0' for y in range(-24, 25, 2)])}
def films():
    c = {k: v[1] for k, v in CLIPS.items()}; hold = lambda m: c[m]+[c[m][-1]]*14+c[m][::-1]
    down = [c['climb'][max(0, 11-int(i*2.2))] for i in range(6)]   # the app starts her fall in the middle of the clip
    out = {k: (30, c[k]*n) for k, n in (('come', 1), ('sniff', 1), ('lick', 1), ('look', 4), ('back', 1), ('skid', 6), ('climb', 1), ('peek', 3), ('dangle', 4))}
    out.update({m: (20, hold(m)*2) for m in ('alert', 'unsure', 'worried', 'droop')}, shake=(20, c['shake']+[c['shake'][-1]]*6), watch=(12, c['watch']), turn=(30, c['turn']+c['turn'][::-1]))
    out['the-trip'] = (30, [c['come'][0]]*12+c['come']+c['sniff']+c['lick']+c['look']*2+c['back']+[c['back'][-1]]*15); out['hanging-on'] = (30, c['skid']*3+down+c['peek']*2+c['climb']+[c['climb'][-1]]*15); return out
def main():
    global OUT
    a = argparse.ArgumentParser(); a.add_argument('clips', nargs='*'); a.add_argument('--from', dest='src'); a.add_argument('--again', action='store_true'); a.add_argument('--out', default=OUT); a = a.parse_args(); OUT = a.out; F = f'{OUT}/preview'; os.makedirs(F, exist_ok=True); P = None
    want = a.clips or list(CLIPS); name = lambda j: f"{a.src or F}/real_{j.replace(':', '_')}.png"; has = {}
    for c in want:
        for j in CLIPS[c][1]:
            if not a.src and (a.again or not os.path.exists(name(j))): P = P or preview.Painter(5); P.draw(j).save(name(j)); print(j, flush=True)
    def get(j):
        if j not in has: im = Image.open(name(j)).convert('RGBA'); bg = Image.new('RGBA', im.size, (13, 13, 17, 255)); bg.alpha_composite(im); has[j] = bg.convert('RGB')
        return has[j]
    for c, (fps, J) in films().items():
        if all(os.path.exists(name(j)) for j in J): preview.film([get(j) for j in J], f'{OUT}/{c}.mp4', fps); print(c, len(J)/fps, 's')
    for c in want:
        J = CLIPS[c][1]; ims = [get(j).resize((240, 240), Image.LANCZOS) for j in J]
        if c in moves.PARTS['near']: ims = [preview.marks(i, j) for i, j in zip(ims, J)]
        preview.sheet(ims, min(8, len(J)), [j.split(':', 1)[1] for j in J]).save(f'{OUT}/{c}.jpg', quality=88)
if __name__ == '__main__': main()
