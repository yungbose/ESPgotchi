"""Render the whole artwork pack in one Blender run, skipping pictures that exist, so it can stop and resume.
The core pack goes to one folder; `--full CORE_DIR` makes the larger one, copying what the core pack already has.
Everything at once: python3 render_all.py DIR --everything   makes DIR/pack2 (core pack), DIR/near2 (close-ups and hanging on), then DIR/full2 (larger pack, with what the other two hold copied in), each with its joints.json first; run it again to resume.
DOG=NAME in the environment renders the dog on the card dogs/NAME.py.
Part of it:         python3 render_all.py OUT_DIR [stills|blinks|clips|holds|hold:POSE|watch|close|near:PART|hang:PART|MOVE|JOB ...] [--samples N] [--force] [--list]"""
import argparse, os, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); BLENDER = os.environ.get('BLENDER', '/Applications/Blender.app/Contents/MacOS/Blender')
def stills():
    near = lambda r: sorted(r, key=abs)   # middle views first, so a half-finished folder is already useful
    return [f'body:{y}:{p}' for p in (0, 1, -1) for y in near(range(-24, 25, 2))]+[f'tail:{w}:{y}' for y in near(range(-24, 25, 6)) for w in range(-24, 25, 8)]+[f'lean:{s}:{h}' for h in (0, 1, -1) for s in range(-4, 5)]
def blinks(): return [f'blink:{y}:{n}' for y in sorted(range(-24, 25, 2), key=abs) for n in (0, 1)]   # drawn over the body picture of the same yaw
def moves(names):
    import rig
    return [f'clip:{m}:{f}' for m in names for f in range(rig.CLIPS[m][0])]
def watches(): return [f'watch:{x}:{y}' for y in (0, 1, -1) for x in sorted(range(-3, 4), key=abs)]
def close_ups():
    """Her trip to the glass and hanging on, already 30 pictures a second: the larger pack only."""
    import moves
    return [f'{k}:{p}:{f}' for k in ('near', 'hang') for p, (n, _) in moves.PARTS[k].items() for f in range(n)]
def numbers(job):
    """What joints.json holds for a picture: her pose for the blocks, or what touches the glass. None: nothing to say."""
    import moves, rig
    kind, *v = job.split(':'); v = [rig.number(x) for x in v]
    if kind == 'near': return moves.touch(*v)
    pose = rig.job(kind, *v)[0]; return rig.joints(pose) if kind in ('clip', 'hold', 'hang', 'watch', 'lean') or kind == 'body' and pose else None
def write_joints(out, pairs):
    """Adds to what is there, so that rendering one move again does not forget the others."""
    import json
    path = out+'/joints.json'; J = json.load(open(path)) if os.path.exists(path) else {}
    for j, s in pairs:
        v = numbers(j); J.pop(f'real_{s}', None)
        if v: J[f'real_{s}'] = v
    json.dump(J, open(path+'.tmp', 'w'), indent=0); os.replace(path+'.tmp', path); print(len(J), 'poses in joints.json', flush=True)
def holds(): return [f'hold:{p}:{y}' for p in ('lie', 'back', 'curl') for y in range(-24, 25, 6)]
def full():
    """The larger pack as (job, file stem). Same moves and names; only the steps are finer:
    body yaw in whole degrees, pitch -2..2 in steps of 4 degrees; lean side -7..7 and height -2..2, where 7 and 2 are full; tail and holds every 2 degrees; clips 30 a second."""
    import rig
    near = lambda r: sorted(r, key=abs); g = lambda v: f'{v:.6g}'; Y = near(range(-24, 25)); out = [(f'body:{y}:{g(p/2)}', f'body_{y}_{p}') for p in (0, 1, -1, 2, -2) for y in Y]+[(f'tail:{w}:{y}', f'tail_{w}_{y}') for y in near(range(-24, 25, 2)) for w in range(-24, 25, 8)]
    out += [(f'lean:{g(s*4/7)}:{g(h/2)}', f'lean_{s}_{h}') for h in (0, 1, -1, 2, -2) for s in range(-7, 8)]+[(f'blink:{y}:{n}', f'blink_{y}_{n}') for y in Y for n in (0, 1)]
    for m in ORDER:
        N = rig.CLIPS[m][0]; K = N*3//2 if m == 'rub' else round((N-1)*1.5+1e-9)+1   # rub is a loop; the rest keep their first and last frame
        out += [(f'clip:{m}:{g(i/1.5 if m == "rub" else i*(N-1)/(K-1))}', f'clip_{m}_{i}') for i in range(K)]
        for p in {'lie': ['lie'], 'rub': ['back'], 'curl': ['curl']}.get(m, []): out += [(f'hold:{p}:{y}', f'hold_{p}_{y}') for y in near(range(-24, 25, 2))]
    out += [(j, j.replace(':', '_')) for j in watches()+close_ups()]; return out
ORDER = ['tilt', 'paw', 'spin', 'lie', 'flop', 'rub', 'curl', 'treat', 'sneeze', 'glance', 'earl', 'earr', 'alert', 'unsure', 'worried', 'droop', 'shake']
def make_full(out, core, samples, dry, close=None):
    import collections, shutil
    J = full(); have = {j: f"{core}/real_{j.replace(':', '_')}.png" for j in jobs(['stills', 'blinks', 'clips', 'holds', 'watch'])}
    if close: have.update({j: f"{close}/real_{j.replace(':', '_')}.png" for j in close_ups()})
    print(dict(collections.Counter('_'.join(s.split('_')[:2 if s[:4] in ('clip', 'hold', 'near', 'hang') else 1]) for _, s in J)), len(J), 'pictures', flush=True)
    os.makedirs(out, exist_ok=True); path = lambda s: f'{out}/real_{s}.png'; same = [(j, s) for j, s in J if j in have]; print(len(same), 'ready in the other folders,', len(J)-len(same), 'new', flush=True)
    if dry: return
    for j, s in same:
        if not os.path.exists(path(s)): shutil.copyfile(have[j], out+'/copy.tmp'); os.replace(out+'/copy.tmp', path(s))
    write_joints(out, J)
    for f in ('hair.bin', 'hairs.json', 'strands.json'): shutil.copyfile(f'{core}/{f}', f'{out}/{f}')
    left = render(out, samples, lambda: [f'{j}=real_{s}' for j, s in J if not os.path.exists(path(s))]); check_loose(out, J); print('MISSING' if left else 'ALL DONE', len(left), flush=True); return left
def render(out, samples, missing, tries=6):
    """Render until nothing is missing. A fresh Blender every 150 pictures keeps memory flat; if one is stopped, wait a little and go on. -> what is still missing"""
    todo = missing(); print(len(todo), 'to render', flush=True)
    while todo and tries:
        blender(out, samples, todo[:150]); now = missing()
        if len(now) == len(todo): tries -= 1; print('nothing came of that; waiting two minutes', flush=True); time.sleep(120)
        todo = now
    return todo
def loose(path, faint=24):
    """Pixels that hang in the air, joined to nothing: bits of the old picture left behind by a head-only move, or a stray."""
    import numpy as np
    from PIL import Image
    a = np.array(Image.open(path).convert('RGBA'))[..., 3] > faint; on = np.zeros_like(a); ys, xs = np.nonzero(a); on[ys.max()-20, xs[ys == ys.max()-20]] = True
    while True:   # grow from her feet until nothing more joins; gaps of two pixels count as joined
        g = on.copy()
        for _ in range(3): g[1:] |= g[:-1]; g[:-1] |= g[1:]; g[:, 1:] |= g[:, :-1]; g[:, :-1] |= g[:, 1:]
        g = (g & a) | on
        if (g == on).all(): return int((a & ~on).sum())
        on = g
def check_loose(out, pairs):
    """The neutral picture has a loose hair or two of its own; a head-only picture may not have many more. The treat in the air is meant."""
    import rig
    p = lambda s: f'{out}/real_{s}.png'
    if not os.path.exists(p('body_0_0')): return
    H = [s for j, s in pairs if (j[:5] == 'watch' or j[:4] == 'clip' and j.split(':')[1] in rig.HEAD_ONLY) and os.path.exists(p(s)) and not rig.job(*map(rig.number, j.split(':')))[0].get('treat')]; n0 = loose(p('body_0_0')); bad = {s: n for s in H for n in [loose(p(s))] if n > n0+40}; print(len(H), 'head-only pictures checked for bits left behind:', bad or 'none', flush=True)
def make_core(out, J, samples, force=False):
    import shutil, rig
    path = lambda j: f"{out}/real_{j.replace(':', '_')}.png"; os.makedirs(out, exist_ok=True); write_joints(out, [(j, j.replace(':', '_')) for j in J])
    if force: blender(out, samples, J, True)
    left = render(out, samples, lambda: [j for j in J if not os.path.exists(path(j))])
    for m in rig.HEAD_ONLY+('paw',):  # these start and end as the neutral picture, to the last pixel
        for f in (0,) if m in rig.HELD else (0, rig.CLIPS[m][0]-1):
            if f'clip:{m}:{f}' in J and os.path.exists(path('body:0:0')): shutil.copyfile(path('body:0:0'), path(f'clip:{m}:{f}'))
    if 'body:0:0' in J and os.path.exists(path('body:0:0')): hairs(out)
    check_loose(out, [(j, j.replace(':', '_')) for j in J])
    print('MISSING' if left else 'ALL DONE', len(left), flush=True); return left
def blender(out, samples, todo, force=False): subprocess.run(['nice', '-n', '10', BLENDER, '-t', '4', '-b', '--factory-startup', '-P', HERE+'/lebu.py', '--', 'real', out, str(samples), ','.join(todo)], env=dict(os.environ, **({'FORCE': '1'} if force else {})))
def jobs(what):
    out = []
    for w in what:
        if w.count(':') == 2 and w.split(':')[2]: out.append(w)      # one picture, as lebu.py names it
        elif w == 'stills': out += stills()
        elif w == 'blinks': out += blinks()
        elif w[:5] == 'hold:': out += [j for j in holds() if j.startswith(w+':')]
        elif w == 'holds': out += holds()
        elif w == 'watch': out += watches()
        elif w == 'close': out += close_ups()
        elif w[:5] in ('near:', 'hang:'): out += [j for j in close_ups() if j.startswith(w+':')]
        elif w == 'clips': import rig; out += moves(rig.CLIPS)
        else: out += moves([w])
    return out
def hairs(out):
    """Guide hairs for the live coat, coloured from the neutral picture and filtered as export.py does: hairs.json, and hair.bin for the pack."""
    import glob, json, math
    import numpy as np
    from PIL import Image, ImageFilter
    from model import MODELS
    from model_bin import hair_bin
    import rig
    grooms = glob.glob(HERE+f"/.work/groom_{os.environ.get('DOG', 'lebu')}_*.npz")
    if not grooms: print('no live hairs: nothing was rendered here for this dog'); return
    J = dict(np.load(max(grooms, key=os.path.getmtime))); G = J['P']; r = np.random.default_rng(4); P, kind, part = J['P'], J['kind'], J['part']; W_ = np.empty((len(P), len(rig.NAMES)))
    for i, p in enumerate(('body', 'arm', 'hip', 'tail')): W_[part == i] = rig.weights(P[part == i, 0], p)
    TURN, _ = rig.blend(W_, {}); P = rig.strands(P, W_, {}, None, kind == 3);   # with her ears where they rest, as the blocks are
    ln = np.linalg.norm(np.diff(P, axis=1), axis=2).sum(1); m = MODELS['real']; ex, ey, ez, er = m['eye']; nk = m['neck'][1]
    x, y, z = P[:, 0].T; near = np.linalg.norm(np.stack([np.abs(x)-ex, y-ey, z-ez], 1), axis=1) < er+1.5; ok = (kind != 3) & (part != 3) & ~near & ~((y > nk-1.2) & (y < 20.8) & (z > 1.2) & (np.abs(x) < 5) & (kind != 2)); w = ok*np.where(kind == 2, 3.5, np.clip(ln/3, .12, 1)); w[(y > nk+.8) & (kind != 2)] *= .4
    V = {p: J['v_'+p] for p in ('body', 'arm', 'hip')}; N = {}
    for p, v in V.items():
        f = J['f_'+p]; c = np.cross(v[f[:, 1]]-v[f[:, 0]], v[f[:, 2]]-v[f[:, 0]]); n = np.zeros_like(v); [np.add.at(n, f[:, i], c) for i in range(3)]; N[p] = n/np.linalg.norm(n, axis=1, keepdims=True)
    im = Image.open(out+'/real_body_0_0.png').convert('RGBA'); sm = np.array(im.filter(ImageFilter.GaussianBlur(1.6))); al = np.array(im)[..., 3]; H = []; c, s = math.cos(math.radians(6)), math.sin(math.radians(6))
    for i in r.choice(len(P), 9000, replace=False, p=w/w.sum()):
        p = ('body', 'arm', 'hip')[part[i]]; n = TURN[i]@N[p][((V[p]-G[i, 0])**2).sum(1).argmin()]
        if n[2] < -.35: continue
        q = P[i][[0, 2, 3, 5]]; k = 2 if kind[i] == 2 else int(J['col'][i, 0] > .3); a, b, d = q[2]*11.6-[0, 17.9*11.6, 0]; b, d = b*c-d*s, b*s+d*c; g = 826.7/(826.7-d); u, v = int(240+a*g), int(240-b*g)
        t = sm[v, u, :3] if n[2] > .1 and 0 <= u < 480 and 0 <= v < 480 and al[v, u] > 200 else ((26, 22, 24), (190, 180, 172), (34, 25, 22))[k]; H.append([round(float(e), 2) for e in q.ravel()]+[round(float(e), 3) for e in n]+[k]+[int(e) for e in t])
    json.dump([h[:16] for h in H[:4000]], open(out+'/strands.json', 'w'), separators=(',', ':'))   # root, three points, normal, kind
    H = H[:5000]; json.dump(H, open(out+'/hairs.json', 'w'), separators=(',', ':')); open(out+'/hair.bin', 'wb').write(hair_bin({'hairs': H})); print(len(H), 'live hairs, by kind', [sum(h[15] == k for h in H) for k in range(3)], flush=True)
CORE = ['stills', 'blinks', 'tilt', 'paw', 'spin', 'lie', 'hold:lie', 'flop', 'rub', 'hold:back', 'curl', 'hold:curl', 'treat', 'sneeze', 'glance', 'earl', 'earr', 'alert', 'unsure', 'worried', 'droop', 'shake', 'watch']
if __name__ == '__main__':
    a = argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('what', nargs='*', default=CORE); a.add_argument('--samples', type=int, default=24); a.add_argument('--force', action='store_true'); a.add_argument('--list', action='store_true'); a.add_argument('--full', metavar='CORE_DIR'); a.add_argument('--everything', action='store_true'); a = a.parse_args(); a.out = os.path.abspath(a.out); J = jobs(CORE if a.everything else a.what)
    if a.list and not a.full: print(len(J), 'pictures'); print('\n'.join(j for j in J if not os.path.exists(f"{a.out}/real_{j.replace(':', '_')}.png"))); sys.exit()
    if a.everything:
        A, B, C = (f'{a.out}/{n}' for n in ('pack2', 'near2', 'full2'))
        for d, P in ((A, [(j, j.replace(':', '_')) for j in J]), (B, [(j, j.replace(':', '_')) for j in close_ups()]), (C, full())): os.makedirs(d, exist_ok=True); write_joints(d, P)
        now = lambda n: print('STAGE', n, time.strftime('%H:%M:%S'), flush=True); now('1 pack2'); x = make_core(A, J, a.samples); open(A+'.done', 'w').write(f'{len(x)}\n'); now('2 near2'); y = make_core(B, close_ups(), a.samples); open(B+'.done', 'w').write(f'{len(y)}\n'); now('3 full2'); z = make_full(C, A, a.samples, False, B); open(C+'.done', 'w').write(f'{len(z)}\n'); now('end'); sys.exit(bool(x or y or z))
    sys.exit(bool(make_full(a.out, a.full, a.samples, a.list) if a.full else make_core(a.out, J, a.samples, a.force)))
