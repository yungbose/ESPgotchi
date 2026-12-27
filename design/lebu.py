"""Render the lifelike dog with a transparent background: Lebu, or DOG=NAME for the card dogs/NAME.py.
blender -b --factory-startup -P lebu.py -- real OUT_DIR SAMPLES job[,job...] [strands.json]
job = body:yaw:pitch | blink:yaw:n (0 half, 1 closed; needs the body picture) | tail:wag:yaw | lean:side:height | clip:move:frame | hold:pose:yaw | watch:x:y | near:part:frame | hang:part:frame | mood:NAME (alert, unsure or worried)
pitch -1 0 1 means -2, 6 and 14 degrees; numbers may be fractions, and job=NAME sets the file name. A picture that exists is skipped unless FORCE=1. joints.json gets the joints of clips and holds.
Every strand of fur is laid by this file: roots on a skin mesh, combed along a flow field, gathered into locks, then moved by rig.py."""
import bpy, bmesh, hashlib, json, math, os, sys, time
import numpy as np
from mathutils import Vector, Matrix, noise
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from model import CARD, MODELS, dog, white, lips
import rig
from rig import smooth
A = sys.argv[sys.argv.index('--')+1:]; name, out, samples, jobs = A[0], A[1], int(A[2]), [j for j in A[3].split(',') if j]
assert name == 'real', 'only the lifelike model is rendered; the plush one was rejected'
M = MODELS['real']; F_ = M['fur']; K = .1; DENS = float(os.environ.get('DENS', 1)); SIZE = int(os.environ.get('SIZE', 960)); t0 = time.time()
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; rng = np.random.default_rng(7)
def B(p): p = np.asarray(p, float); return np.stack([p[..., 0], -p[..., 2], p[..., 1]], -1)*K   # model units to Blender
def say(*a): print(*a, round(time.time()-t0), flush=True)
unit = lambda v: v/np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True))
EYE = np.array(M['eye'][:3]); ER = M['eye'][3]; NOSE = np.array(M['nose'][:3]); EX, EY = M['ear']

# ---------- skin meshes ----------
def fuse(parts, vox, it):
    """Ellipsoids melted into one smooth skin. Returns vertices (model units) and triangles."""
    objs = []
    for _, x, y, z, rx, ry, rz, rot in parts:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=20, radius=1); o = bpy.context.object
        o.matrix_world = Matrix.Translation(B((x, y, z))) @ Matrix.Rotation(math.radians(-rot), 4, 'Y') @ Matrix.Diagonal((rx*K, rz*K, ry*K, 1)); objs.append(o)
    bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in objs]; bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1: bpy.ops.object.join()
    d = bpy.context.object; bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for t, kw in (('REMESH', dict(mode='VOXEL', voxel_size=vox)), ('SMOOTH', dict(factor=.5, iterations=it)), ('TRIANGULATE', {})):
        m = d.modifiers.new(t, t); [setattr(m, k, v) for k, v in kw.items()]; bpy.ops.object.modifier_apply(modifier=m.name)
    v = np.empty(len(d.data.vertices)*3, 'f'); d.data.vertices.foreach_get('co', v); v = v.reshape(-1, 3)/K; f = np.empty(len(d.data.polygons)*3, 'i'); d.data.polygons.foreach_get('vertices', f)
    bpy.data.objects.remove(d); return np.stack([v[:, 0], v[:, 2], -v[:, 1]], -1).astype(float), f.reshape(-1, 3)
def normals(v, f):
    c = np.cross(v[f[:, 1]]-v[f[:, 0]], v[f[:, 2]]-v[f[:, 0]]); n = np.zeros_like(v)
    for i in range(3): np.add.at(n, f[:, i], c)
    return unit(n)
def nz(p, k, seed=0):
    """Smooth noise vectors at points p."""
    return np.array([noise.noise_vector(Vector((a*k+seed, b*k, c*k))) for a, b, c in p.tolist()]) if len(p) else np.zeros((0, 3))
def whiteness(p, tail=False, soft=.3, wob=1):
    """Her markings with a ragged edge in which single white and black hairs mix."""
    q = p + nz(p, .8)*[.45*wob, .8*wob, .45*wob]*np.where(p[:, 1:2] > 15.6, .4, 1) + rng.normal(0, soft, p.shape)*np.where(p[:, 1:2] > 15.6, .55, 1); r = np.array([white(M, *a, tail) for a in q.tolist()]); a = np.abs(p[:, 0]); s = smooth(a, 1.0, 2.2)*smooth(p[:, 1], 20, 19.2)*(p[:, 1] > 16.9)*(p[:, 2] > 4.4); b = (p[:, 1] > 20.6)*(p[:, 2] > 1.6); r = r & ~(b & (nz(p, 2.6, 9)[:, 1]+rng.normal(0, .20, len(p)) > .60)); return r if tail else r & ~((s > .05) & (nz(p, 6.5)[:, 0]+rng.normal(0, .22, len(p)) > .62-.42*s))
AX = unit(np.array([.66, .75, 0]))  # her left ear, root to tip
def cup(v):
    """The ears are shells, hollow at the front."""
    a = np.abs(v[:, 0]); d = np.stack([a-5.6, v[:, 1]-23.6], -1); u = d@AX[:2]; w = d@np.array([AX[1], -AX[0]]); half = np.interp(u, [-1, 2, 5, 9], [3.2, 3.2, 2.3, .8]); c = np.clip(1-(w/half)**2, 0, 1)*smooth(u, .2, 1.8)*(1-smooth(u, 6.5, 9)); v[:, 2] -= 1.0*c; return v
FOLD = 0.2
def body_skin():
    v, f = fuse([p for p in M['parts'] if p[0] not in ('leg', 'paw', 'toe', 'haunch')], .024, 8); v = cup(v); n = normals(v, f)
    return v-n*np.array([lips(M, *a) for a in v.tolist()])[:, None]*FOLD, f   # a real fold for the mouth; the fur that grows over it half hides it
def pair(parts, it):
    v, f = fuse(parts, .0125, it); return np.concatenate([v, v*[-1, 1, 1]]), np.concatenate([f, f[:, ::-1]+len(v)])

# ---------- combing ----------
def eyes_away(p):
    q = np.stack([np.abs(p[:, 0]), p[:, 1], p[:, 2]], -1)-EYE; d = np.linalg.norm(q*[1, 1, .8], axis=1); r = unit(q*[1, 1, .3]); r[:, 0] *= np.sign(p[:, 0]); return d, r
def ear_uv(p):
    s = np.sign(p[:, 0]); d = np.stack([np.abs(p[:, 0])-5.6, p[:, 1]-23.6], -1); return d@AX[:2], d@np.array([AX[1], -AX[0]]), s
def is_ear(p): return smooth(ear_uv(p)[0], -.2, 1.4)*smooth(np.abs(p[:, 0]), 4.4, 5.6)*(p[:, 1] > 21.5)
TX = np.array([[t[2], t[1], t[3]] for t in M['tail']])
def flow(p, part):
    """Which way the coat lies at p, before it is laid along the skin."""
    x, y, z = p.T; s = np.sign(x)
    if part == 'tail':
        g = lambda q: np.stack([np.interp(q, TX[:, 0], TX[:, 1]), q, np.interp(q, TX[:, 0], TX[:, 2])], -1); return unit(g(y+.6)-g(y-.6))
    if part == 'arm':
        t = smooth(y, 2.4, 1.0); return unit(np.stack([.05*s, -1+.75*t, -.12+1.2*t], -1))
    if part == 'hip':
        t = smooth(y, 2.8, 1.2)*smooth(z, .5, 2); return unit(np.stack([.12*s, -1+.75*t, -.30+1.4*t], -1))
    body = np.stack([.05*x, -np.ones_like(x), np.where(z > 0, .10, -.12)], -1); h = smooth(y, 14.6, 17.2)[:, None]
    face = unit((p-NOSE-[0, .3, .6])*[1, 1, 1]); face = face+np.stack([0*x, -.45*smooth(np.abs(x), 3, 5.5)*smooth(y, 22.5, 19)-.8*smooth(y, 17.6, 16), 0*x], -1)
    d, r = eyes_away(p); k = (1-smooth(d, 1.5, 3.0))[:, None]; into = np.minimum(0, (face*r).sum(1, keepdims=True)); face = unit(face-into*r*k*1.15+r*k*.06)
    e = is_ear(p)[:, None]; u, w, _ = ear_uv(p); ear = np.stack([s*(AX[0]+.16*w*AX[1]), AX[1]-.16*w*AX[0], 0*x], -1)
    return unit(body*(1-h)+unit(face*(1-e)+ear*e)*h)
def coat(p, n, part):
    """Hair length and how far it stands off the skin."""
    x, y, z = p.T; a = np.abs(x)
    long = dog.LENGTH; up = dog.STANDS
    if part == 'tail': return np.interp(y, [3, 6, 9, 12, 16], [2.0, 3.2, 5.0, 5.6, 5.0])*long['tail'], np.full(len(p), .42*up)
    if part == 'arm': return (np.interp(y, [.6, 2, 4, 8, 10], [.32, .5, .85, 1.6, 2.6])+.9*smooth(-n[:, 2], .2, .9)*smooth(y, 2.5, 4.5))*long['legs'], np.full(len(p), .16*up)
    if part == 'hip': return np.where(z > 1.6, np.interp(y, [.6, 2, 3], [.32, .55, 1.6]), np.interp(y, [.5, 2, 5, 8], [1.0, 1.9, 2.9, 3.2]))*long['legs'], np.full(len(p), .2*up)
    body = np.interp(y, [0, 4, 8, 13, 16], [1.6, 2.6, 3.4, 3.5, 2.6])+.8*smooth(z, -.5, 1.5)*smooth(y, 6, 8)
    dn = np.linalg.norm(p-NOSE, axis=1); face = np.interp(dn, [.6, 1.6, 3, 5, 8, 12], [.26, .40, .52, .78, 1.15, 1.6])+2.3*smooth(a, 4.4, 6)*smooth(z, 1.8, -.2)*smooth(y, 23.5, 21); face += .9*smooth(y, 17.2, 15.8)
    face = np.where(eyes_away(p)[0] < 2.2, np.minimum(face, .5), face); u, w, _ = ear_uv(p); half = np.interp(u, [-1, 2, 5, 9], [3.2, 3.2, 2.3, .8]); edge = smooth(np.abs(w)/half, .55, 1)
    ear = .75+edge*1.2+.7*smooth(-n[:, 2], 0, .5); e = is_ear(p); h = smooth(y, 14.8, 16.8); l = body*long['body']*(1-h)+(face*long['face']*(1-e)+ear*long['ears']*e)*h
    return l, (.20+.12*h*e+.10*(1-h))*up
SEG = 6
def grow(p, n, L, lift, part, bvh, fall=0., d0=None, hug=True, turn=.55):
    """Lay strands from roots p: follow the flow, stay just above the skin, and fall if asked."""
    P = np.empty((len(p), SEG, 3)); P[:, 0] = p; st = (L/(SEG-1))[:, None]; f = flow(p, part)
    if d0 is None: t = f-(f*n).sum(1, keepdims=True)*n; d0 = unit(unit(t)+n*(lift*1.6)[:, None]+rng.normal(0, .09, p.shape))
    d = d0; q = p
    for i in range(1, SEG):
        q = q+d*st; s = i/(SEG-1)
        if hug:
            H = np.empty_like(q); D = np.empty(len(q))
            for j, a in enumerate(q.tolist()):
                c, m, _, _ = bvh.find_nearest(Vector(a)); H[j] = m; D[j] = (Vector(a)-c).dot(m)
            want = .04+lift*L*s*.42; q = q+H*np.where(fall > 0, np.maximum(0, .12+.1*s-D), np.clip(want-D, 0 if part == 'tail' else -.5, .8))[:, None]*.85
            t = flow(q, part); t = unit(t-(t*H).sum(1, keepdims=True)*H); d = unit(d*(1-turn)+t*turn+H*(lift*.35)[:, None]) if fall == 0 else d
        elif fall == 0: f = flow(q, part); d = unit(d*.5+unit(f-(f*n).sum(1, keepdims=True)*n)*.5+n*(lift*.3)[:, None])
        if fall: d = unit(d+np.array([0, -1, 0])*fall)
        P[:, i] = q
    return P
def locks(P, size, k, power=1.2):
    """Gather strands into tapering locks about `size` units across."""
    N = len(P); o = rng.permutation(N); _, i = np.unique(np.floor((P[o, 0]+rng.random(3))/size), axis=0, return_index=True); c = o[i]; kd = KDTree(len(c))   # one leader per cell
    for i, j in enumerate(c): kd.insert(P[j, 0], i)
    kd.balance(); g = c[[kd.find(a)[1] for a in P[:, 0].tolist()]]; s = np.linspace(0, 1, SEG)[None, :, None]**power; k = k*rng.uniform(.6, 1.15, (N, 1, 1))
    G = P[g]; off = P[:, :1]-G[:, :1]; return P+(G+off*.22-P)*np.clip(k, 0, .97)*s, g
def wave(P, g, amp, freq):
    s = np.linspace(0, 1, SEG)[None, :]; rs = np.random.default_rng(3); ph = rs.uniform(0, 6.28, (len(P)+1, 2)); am = rs.uniform(.3, 1.2, len(P)+1); a = dog.CURL*amp*am[g][:, None]*s
    return P+np.stack([a*np.sin(s*freq*6.28+ph[g, 0:1]), 0*a, a*np.cos(s*freq*5.5+ph[g, 1:2])], -1)
def scatter(v, f, dens):
    """Random roots on the skin, dens strands per square unit at each triangle."""
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]; ar = np.linalg.norm(np.cross(b-a, c-a), axis=1)/2; w = ar*dens; k = rng.choice(len(f), int(w.sum()*DENS), p=w/w.sum()); r = rng.random((len(k), 2)); r = np.where(r.sum(1, keepdims=True) > 1, 1-r, r)
    return a[k]+(b[k]-a[k])*r[:, :1]+(c[k]-a[k])*r[:, 1:], k
BLACK = np.array(dog.DARK); WHITE = np.array(dog.LIGHT)
def tint(w):
    n = len(w); c = np.where(w[:, None], WHITE*rng.uniform(.80, 1.06, (n, 1)), BLACK*np.exp(rng.normal(0, dog.VARIED, (n, 1)))*(1+np.array([.35, .10, 0])*np.clip(rng.normal(.2, .6, (n, 1)), 0, 2))); return np.clip(c, 0, .95)
PARTS = ('body', 'arm', 'hip', 'tail')
# which hairs are white in the finished artwork. Blender's noise does not repeat exactly from run to run, so Lebu's choice is kept beside her card.
# It goes by the number of the hair: once her shape or her coat's length changes it is meaningless, so another dog has no such file.
# Only her head and body are kept: the kept legs and tail no longer fitted the hairs, and came out speckled. The rule draws them well.
FIXED = np.load(CARD[:-3]+'.npz') if os.path.exists(CARD[:-3]+'.npz') else None
def groom():
    """Everything that never changes: skins, and strands as rest points, colour, width and skinning weights."""
    S = {'body': body_skin(), 'arm': pair(F_['arm'], 3), 'hip': pair(F_['hip'], 3), 'tail': fuse(M['tail'], .024, 8)}; out_ = {}; say('skins', {k: len(v[0]) for k, v in S.items()}); strands = []
    def add(P, w, part, rad, kind, col=None):
        strands.append(dict(P=P, col=tint(w) if col is None else col, part=np.full(len(P), PARTS.index(part)), rad=np.broadcast_to(rad, len(P)).copy(), kind=np.full(len(P), kind), tail=np.full(len(P), part == 'tail'), white=w))
    for part, (v, f) in S.items():
        n = normals(v, f); bvh = BVHTree.FromPolygons(v.tolist(), f.tolist()); c = v[f].mean(1); cn = unit(n[f].sum(1)); L, _ = coat(c, cn, part); dens = np.clip(5.2/(L*.034), 34, 330)
        if part == 'body':
            q = np.linalg.norm(np.stack([np.abs(c[:, 0]), c[:, 1], c[:, 2]], -1)-EYE, axis=1); fold = np.array([lips(M, *a) for a in c.tolist()]); dens = dens*(q > ER*.96)*(((c-NOSE)/[1.12, .86, .8])**2).sum(1).__gt__(1)*(fold < .84)
            u, w, _ = ear_uv(c); inner = is_ear(c)*smooth(cn[:, 2], .1, .5)*(1-smooth(np.abs(w), .8, 1.9)); dens = dens*(1-.55*inner)
        p, k = scatter(v, f, dens); m = cn[k]; L, lift = coat(p, m, part); L = dog.grown(p, L, part); N = len(p); L = L*rng.uniform(.68, 1.08, N); lift = lift*rng.uniform(.6, 1.5, N)*np.where(rng.random(N) < .03, 2.2, 1); w = whiteness(p, part == 'tail', *((.13, .45) if part in ('arm', 'hip') else ()))
        if FIXED is not None and DENS == 1 and part in FIXED and FIXED[part+'_n'] == N: w = np.unpackbits(FIXED[part], count=N).astype(bool)
        if part == 'arm': w |= np.array([white(M, *a) for a in p.tolist()]) & (p[:, 0] > 0)
        long = L > 1.3; P = np.empty((N, SEG, 3))
        for g, hug in ((long, True), (~long, False)): P[g] = grow(p[g], m[g], L[g], lift[g], part, bvh, hug=hug)
        if part == 'tail': P += (m[:, None]*(.62-.5*smooth(p[:, 1], 13, 15.5))[:, None, None]+np.array([.05, -.25, 0]))*(L[:, None, None]*np.linspace(0, 1, SEG)[None, :, None]**1.6)*.42
        P[~long] = locks(P[~long], .30, .38)[0]
        if long.any(): Q, _ = locks(P[long], .34, .55); Q, g = locks(Q, 1.0 if part != 'tail' else .8, .66); P[long] = wave(Q, g, .16 if part != 'tail' else .22, .7)
        col = tint(w)
        if part == 'body': col *= 1+dog.BROW_PALE*(~w*smooth(np.linalg.norm(np.stack([np.abs(p[:, 0])-2.0, (p[:, 1]-21.3)*.8, p[:, 2]-5.9], 1), axis=1), 1.7, .5))[:, None]   # the coat is thinner and paler beside the bridge of her nose; it keeps her brow soft
        add(P, w, part, np.where(long, .0185, .0165), 0, dog.paint(p, w, col, part)); out_[part] = (v, f); say('coat', part, N)
        if part == 'body':  # long silky ear fringe: roots along the lower edge and back of each ear, falling in locks
            u, wd, s = ear_uv(c); O = np.stack([s*AX[1], -AX[0]*np.ones_like(s), 0*s], -1); low = (cn*O).sum(1)
            d = dog.FRINGE*95*smooth(u, -1.2, 0)*(1-.93*smooth(u, 2.6, 5.2))*(1-smooth(u, 6.4, 7.4))*np.clip(smooth(low, .15, .6)+.5*smooth(-cn[:, 2], .1, .5)*smooth(wd, -.6, .6), 0, 1)*(np.abs(c[:, 0]) > 4.9)*(c[:, 1] > 20.6)
            p, k = scatter(v, f, d); m = cn[k]; u, wd, s = ear_uv(p); N = len(p); L = np.interp(u, [-1, 1, 2.6, 4.2, 6, 9], [7.0, 7.6, 5.6, 2.8, 1.3, .7])*dog.LENGTH['fringe']*rng.uniform(.35, 1.08, N); O = np.stack([s*AX[1], -AX[0]*np.ones(N), 0*s], -1); A3 = np.stack([s*AX[0], AX[1]*np.ones(N), 0*s], -1)
            d0 = unit(O*.95+A3*rng.normal(.38, .22, (N, 1))+m*.25+rng.normal(0, .12, (N, 3))); P = grow(p, m, L, np.full(N, .3), part, bvh, fall=.34, d0=d0); P, g = locks(P, .30, .72); P, g = locks(P, 1.25, .86, 1.0); P = wave(P, g, .42, .9)
            col = tint(np.zeros(N, bool))*[1.5, 1.25, 1.05]*np.where(rng.random((N, 1)) < .22, dog.FRINGE_PALE, 1); add(P, np.zeros(N, bool), part, .0165, 2, col); say('fringe', N)
            u = ear_uv(c)[0]; d = 34*smooth(u, 7.4, 8.8)+20*is_ear(c)*smooth(-low, .3, .8)*(1-smooth(u, 2.4, 4.6)); p, k = scatter(v, f, d); m = cn[k]; u, wd, s = ear_uv(p); N = len(p); L = np.interp(u, [0, 2.5, 4.5, 7, 9], [3.0, 2.4, 1.1, .8, 1.5])*dog.LENGTH['ears']*rng.uniform(.45, 1.1, N)
            d0 = unit(np.stack([s*AX[0], AX[1]*np.ones(N), 0*s], -1)+m*.18+rng.normal(0, .10, (N, 3))); P = grow(p, m, L, np.full(N, .3), part, bvh, fall=.05, d0=d0); P, g = locks(P, .8, .72, .9); P = wave(P, g, .14, .7); add(P, np.zeros(N, bool), part, .017, 2, tint(np.zeros(N, bool))*[1.2, 1.1, 1.0]); say('tufts', N)
            p = np.array([[s*(1.0+.8*rng.random()), 18.0+1.1*rng.random(), 7.6-1.1*rng.random()] for s in (-1, 1) for _ in range(9)]+[[s*(2.6+rng.random()), 23.0+.3*rng.random(), 5.0] for s in (-1, 1) for _ in range(2)]); m = np.empty_like(p)
            for i, a in enumerate(p.tolist()): q, e, _, _ = bvh.find_nearest(Vector(a)); p[i] = q; m[i] = e
            N = len(p); L = rng.uniform(2.6, 4.6, N); L[-4:] = 1.5; s = np.sign(p[:, 0]); d0 = unit(m*.55+np.stack([s*.9, rng.normal(-.14, .13, N), rng.normal(-.05, .15, N)], -1)); P = grow(p, m, L, np.full(N, .1), part, bvh, fall=.05, d0=d0, hug=False); add(P, np.ones(N, bool), part, .0095, 3)
    J = {k: np.concatenate([s[k] for s in strands]) for k in strands[0]}
    for part, (v, f) in S.items():  # skin colour, blurred so it never shows an edge under the fur
        of = [(a*.22, b*.22, 0) for a in (-1.5, -.5, .5, 1.5) for b in (-1.5, -.5, .5, 1.5)]; mk = np.array([sum(white(M, x+a, y+b, z, part == 'tail') for a, b, _ in of)/16 for x, y, z in v.tolist()])
        if part == 'body': mk *= 1-np.minimum(1, np.array([lips(M, *a) for a in v.tolist()])*1.15)
        crease = np.zeros(len(v))
        if part in ('arm', 'hip'):  # dark between the toes
            cx = (2.2, 3.02, 1.52, 3.7) if part == 'arm' else (5.12, 5.94, 4.45, 6.6); d = np.sort(np.abs(np.abs(v[:, :1])-np.array(cx)), 1); crease = smooth(d[:, 1]-d[:, 0], .22, .04)*smooth(v[:, 2], *((5.6, 6.3) if part == 'arm' else (4.6, 5.3)))*smooth(v[:, 1], 1.5, 1.1)
        base = np.array(dog.SKIN_DARK)*(1-mk[:, None])+np.array(dog.SKIN_LIGHT)*mk[:, None]
        if part == 'body': u, w, _ = ear_uv(v); i = (is_ear(v)*smooth(normals(v, f)[:, 2], .1, .6)*(1-smooth(np.abs(w), .8, 2.2)))[:, None]; base = base*(1-i)+np.array(dog.SKIN_EAR)*i
        J['skin_'+part] = base*(1-.85*crease[:, None]); J['v_'+part] = v; J['f_'+part] = f
    return J
M = dict(M, blaze=F_['blaze'])
src = open(CARD, 'rb').read()+open(HERE+'/model.py', 'rb').read().split(b'def limb(')[0]+open(os.path.abspath(__file__), 'rb').read().split(b'# ---------- face parts')[0]
cache = os.path.join(HERE, '.work', 'groom_'+os.environ.get('DOG', 'lebu')+'_'+hashlib.md5(src+str(DENS).encode()).hexdigest()[:10]+'.npz')
if os.path.exists(cache): J = dict(np.load(cache)); os.utime(cache)
else: J = groom(); os.makedirs(os.path.dirname(cache), exist_ok=True); np.savez(cache, **J)
THIN = int(os.environ.get('THIN', 1))   # drafts: every so many hairs, that much thicker
if THIN > 1: k = np.sort(np.random.default_rng(1).choice(len(J['P']), len(J['P'])//THIN, replace=False)); J.update({q: J[q][k] for q in ('P', 'col', 'part', 'rad', 'kind', 'tail', 'white')}); J['rad'] = J['rad']*THIN**.5
J['W'] = np.empty((len(J['P']), len(rig.NAMES)))
for i, p in enumerate(PARTS): k = J['part'] == i; J['W'][k] = rig.weights(J['P'][k, 0], p)
say('strands', len(J['P']))
# ---------- face parts, which live in dress.py
import dress
from dress import *
def _face_r():
    """How far the face skin is from the eye's centre in every direction, so the lids melt into the face."""
    t = BVHTree.FromPolygons(J['v_body'].tolist(), J['f_body'].tolist()); G = np.zeros((len(PS), len(TH)))
    for i, p in enumerate(np.radians(PS)):
        for j, h in enumerate(np.radians(TH)):
            d = math.sin(p)*EXX+math.cos(p)*(math.sin(h)*EYY+math.cos(h)*EZZ); hit = t.ray_cast(Vector(EC), Vector(d), 3.0); G[i, j] = hit[3] if hit[3] else (0 if t.find_nearest(Vector(EC+d*1.6))[1].dot(Vector(EC+d*1.6)-t.find_nearest(Vector(EC+d*1.6))[0]) > 0 else 1.9)
    for _ in range(3): G = (np.roll(G, 1, 0)+np.roll(G, -1, 0)+np.roll(G, 1, 1)+np.roll(G, -1, 1)+2*G)/6 if G.size else G
    return np.minimum(G, 2.0)
FACE_R = _face_r()
dress.FACE_R = FACE_R = _face_r(); np.save(HERE+'/.work/face_r.npy', FACE_R)
# ---------- Blender scene ----------
def attr(nt, n):
    a = nt.nodes.new('ShaderNodeAttribute'); a.attribute_name = n; return a
def skin_mat(n, rough, bump=0, scale=30, **k):
    m = bpy.data.materials.new(n); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']; nt.links.new(attr(nt, 'col').outputs['Color'], b.inputs['Base Color']); b.inputs['Roughness'].default_value = rough
    for a, v in k.items(): b.inputs[a.replace('_', ' ')].default_value = v
    if bump:
        t = nt.nodes.new('ShaderNodeTexVoronoi'); t.inputs['Scale'].default_value = scale; q = nt.nodes.new('ShaderNodeBump'); q.inputs['Strength'].default_value = bump; q.inputs['Distance'].default_value = .004; nt.links.new(t.outputs['Distance'], q.inputs['Height']); nt.links.new(q.outputs[0], b.inputs['Normal'])
    return m
def mat_plain(n, col, rough):
    m = bpy.data.materials.new(n); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough; return m
def hair_mat():
    m = bpy.data.materials.new('hair'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); h = nt.nodes.new('ShaderNodeBsdfHairPrincipled'); h.parametrization = 'COLOR'; nt.links.new(attr(nt, 'col').outputs['Color'], h.inputs['Color']); nt.links.new(attr(nt, 'rgh').outputs['Fac'], h.inputs['Roughness']); h.inputs['Radial Roughness'].default_value = .42; h.inputs['Random Roughness'].default_value = .3
    o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(h.outputs[0], o.inputs[0]); return m
class Mesh:
    def __init__(s, n, v, f, col, m):
        s.me = bpy.data.meshes.new(n); s.me.from_pydata(B(v).tolist(), [], f.tolist()); s.me.shade_smooth(); a = s.me.color_attributes.new('col', 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', np.c_[col, np.ones(len(col))].astype('f').ravel()); s.me.materials.append(m); s.o = bpy.data.objects.new(n, s.me); sc.collection.objects.link(s.o)
    def set(s, v): s.me.vertices.foreach_set('co', B(v).astype('f').ravel()); s.me.update(); s.me.update_tag()
    def paint(s, col): s.me.color_attributes['col'].data.foreach_set('color', (col if col.shape[1] == 4 else np.c_[col, np.ones(len(col))]).astype('f').ravel()); s.me.update_tag()
class Hair:
    def __init__(s, n, P, rad, col, m):
        N = len(P); s.cu = bpy.data.hair_curves.new(n); s.cu.add_curves([SEG]*N); s.cu.materials.append(m); s.o = bpy.data.objects.new(n, s.cu); sc.collection.objects.link(s.o); taper = np.array([1, 1, .95, .82, .58, .16])
        s.cu.attributes.new('radius', 'FLOAT', 'POINT').data.foreach_set('value', (rad[:, None]*taper*K).astype('f').ravel()); s.cu.attributes.new('col', 'FLOAT_COLOR', 'CURVE').data.foreach_set('color', np.c_[col, np.ones(N)].astype('f').ravel()); s.cu.attributes.new('rgh', 'FLOAT', 'CURVE').data.foreach_set('value', np.where(col[:, 0] > .3, .36, .23).astype('f')); s.set(P)
    def set(s, P): s.cu.points.foreach_set('position', B(P).astype('f').ravel()); s.cu.update_tag()
    def paint(s, col): s.cu.attributes['col'].data.foreach_set('color', np.c_[col, np.ones(len(col))].astype('f').ravel()); s.cu.attributes['rgh'].data.foreach_set('value', np.where(col[:, 0] > .3, .36, .23).astype('f')); s.cu.update_tag()
J = sole(J); HM = hair_mat(); SM = skin_mat('skin', .75); tl = J['tail'].astype(bool); skins = {p: Mesh(p, J['v_'+p], J['f_'+p], J['skin_'+p], SM) for p in ('body', 'arm', 'hip', 'tail')}; SW = {p: rig.weights(J['v_'+p], p) for p in skins}
coatH = Hair('coat', J['P'][~tl], J['rad'][~tl], J['col'][~tl], HM); tailH = Hair('tailhair', J['P'][tl], J['rad'][tl], J['col'][tl], HM)
MIR = np.array([-1, 1, 1]); bv, bf, bc = ball(); em = skin_mat('eye', .3, Coat_Weight=1., Coat_Roughness=.01, Coat_IOR=1.33, Specular_IOR_Level=0.); eyes = [Mesh('eye', bv, bf, bc, em) for _ in (0, 1)]
rimc = rim(1); lm = skin_mat('lid', .34, Coat_Weight=.35, Coat_Roughness=.2); lids = [Mesh('lid', lid_mesh(1, 0), LID_F, rimc, lm) for _ in (0, 1)]
lcol = np.r_[tint(np.zeros(nl, bool))*(1+1.6*smooth(-LS['psi'], 25, 70))[:, None], np.tile([[.006, .005, .005]], (nh, 1))]; lidH = Hair('lidhair', np.concatenate([lid_fur(1, 0)]*2), np.tile(np.r_[np.full(nl, .0185), np.full(nh, .021)], 2), np.tile(lcol, (2, 1)), HM)
nv_, nf_, nc_ = nose(); nz_ = Mesh('nose', nv_, nf_, nc_, skin_mat('nose', .58, bump=.55, scale=70, Coat_Weight=.40, Coat_Roughness=.34)); claws = []
gv_, gf_ = biscuit(); snack = Mesh('snack', gv_, gf_, np.tile([[.50, .25, .085]], (len(gv_), 1)), skin_mat('snack', .6))
tv_ = ball()[0]*[.85, .20, 1.5]+[0, 17.0, 5.95]; tongue = Mesh('tongue', tv_, ball()[1], np.tile([[.42, .12, .12]], (len(tv_), 1)), skin_mat('tongue', .3)); pv_, pf_, pw_ = pad_mesh(); pads = Mesh('pads', pv_, pf_, np.tile([[.095, .052, .048]], (len(pv_), 1)), skin_mat('pad', .7))
cv_, cf_, cw_ = claw_mesh(); claw = Mesh('claw', cv_, cf_, np.tile([[.022, .017, .015]], (len(cv_), 1)), skin_mat('claw', .3))
_f = J['f_body']; _q = rig.lip_line(J['v_body'][:, 0])-J['v_body'][:, 1]; k = ((_q[_f] > 0).any(1) & (_q[_f] <= 0).any(1) & (J['v_body'][_f][:, :, 2].min(1) > 3.4) & (np.abs(J['v_body'][_f][:, :, 0]).max(1) < 1.6*1.15))   # the row of skin between her lips is the inside of her mouth
me_ = skins['body'].me; me_.materials.append(mat_plain('mouth', (.045, .010, .010), .5)); me_.polygons.foreach_set('material_index', k.astype('i'))
def blink(v): return (v, v) if np.isscalar(v) else v
FIG = Figure(J); FIG.W = J['W']; lick = Mesh('lick', np.zeros((TU*TV, 3)), TONGUE_F, tongue_col(np.zeros(TU*TV)), skin_mat('lick', .30, bump=.55, scale=34, Coat_Weight=.45, Coat_Roughness=.33, Subsurface_Weight=.25, Subsurface_Scale=.05))
shinH = Hair('shins', FIG.xP, FIG.xrad*THIN**.5, FIG.xcol, HM)
def wet_mat(m):
    """Her tongue shines only where nothing presses on it: the fourth number of its colour is how wet it looks."""
    nt = m.node_tree; b = nt.nodes['Principled BSDF']; a = attr(nt, 'col')
    for k, dry_, wet_ in (('Coat Weight', 0., .45), ('Roughness', .85, .30), ('Specular IOR Level', .08, .5)): r_ = nt.nodes.new('ShaderNodeMapRange'); r_.inputs['To Min'].default_value = dry_; r_.inputs['To Max'].default_value = wet_; nt.links.new(a.outputs['Alpha'], r_.inputs['Value']); nt.links.new(r_.outputs[0], b.inputs[k])
wet_mat(bpy.data.materials['lick'])
def put(pose, lag=None):
    """Move everything to a pose. lag is the pose the fur still remembers: tips trail behind and hang towards the floor."""
    G = FIG.move(pose, lag); [skins[p].set(G[p]) for p in skins]; claw.set(G['claw']); pads.set(G['pads']); pads.paint(G['pads_c']); tongue.set(G['tongue']); P = G['coat']; coatH.set(P[~tl]); tailH.set(P[tl]); nz_.set(G['nose']); lidH.set(G['lidfur']); put.lids = G['lidfur'].reshape(-1, 3)
    for i in (0, 1): eyes[i].set(G[f'eye{i}']); lids[i].set(G[f'lid{i}']); lids[i].paint(rim(G[f'open{i}']))
    put.licks = G['lick'] is not None; put.shins = G['shins'] is not None
    if put.shins: shinH.set(G['shins'])
    if put.licks: lick.set(G['lick']); lick.paint(G['lick_c'])
    if pose.get('bare_haunch', False) != put.haunch:   # her own markings on a hind leg that nothing hides
        put.haunch = not put.haunch; c = FIG.hind if put.haunch else dict(coat=J['col'], hip=J['skin_hip'], body=J['skin_body'], shins=FIG.xcol); coatH.paint(c['coat'][~tl]); shinH.paint(c['shins']); [skins[p].paint(c[p]) for p in ('hip', 'body')]
    at = pose.get('treat'); snack.o.hide_render = at is None
    if at: snack.set(gv_@rig.euler(at[1]).T+np.array(at[0]))
    return P
put.haunch = False
OPEN = None
# --- light: soft key, strong coloured rims so black fur reads on black, green spill from the LCD behind her ---
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; bg = w.node_tree.nodes['Background']; bg.inputs[0].default_value = (.8, .85, 1, 1); bg.inputs[1].default_value = .22
def area(p, size, e, col, tgt=(0, 0, 1.7), shape='SQUARE'):
    l = bpy.data.lights.new('a', 'AREA'); l.shape = shape; l.energy = e; l.size = size; l.color = col; o = bpy.data.objects.new('a', l); sc.collection.objects.link(o); o.location = p; o.rotation_euler = (Vector(tgt)-Vector(p)).to_track_quat('-Z', 'Y').to_euler(); return o
key = area((-3.0, -5.4, 4.6), 2.2, 330, (1, .95, .88)); area((0, -6, 1.2), 2.5, 34, (1, 1, 1)).visible_glossy = False; area((4.6, 2.2, 2.6), 1.2, 430, (1, .36, .08)); area((-4.6, 2.2, 2.8), 1.2, 400, (.12, .36, 1)); area((0, 2.6, 5.4), 1.4, 90, (1, .95, .85)); area((0, 3.4, 1.8), 3.2, 60, (.66, .85, .42))
dry = bpy.data.collections.new('dry'); [dry.objects.link(m.o) for m in eyes]; key.light_linking.receiver_collection = dry   # one clean window highlight: the key light skips her eyes
for c in dry.collection_objects: c.light_linking.link_state = 'EXCLUDE'
wet = bpy.data.collections.new('wet'); [wet.objects.link(m.o) for m in eyes]; tip = bpy.data.collections.new('tip'); tip.objects.link(nz_.o)   # catchlights only for the wet parts
area((-2.0, -6.0, 4.7), 1.25, 70, (1, .97, .92), shape='DISK').light_linking.receiver_collection = tip
for p, size, e, col in (((-1.7, -5.6, 5.3), 2.7, 1050, (1, .97, .92)), ((1.6, -5.5, .4), 1.5, 14, (.8, .9, 1))): area(p, size, e, col, shape='DISK').light_linking.receiver_collection = wet
LIGHTS = [(o, o.location.copy()) for o in sc.objects if o.type == 'LIGHT']   # they travel with her when she comes to the glass, so she looks the same there
def carry(by):
    for o, p in LIGHTS: o.location = p+Vector(B(by))
Q = 11.6; F = 826.7; TY = 17.9  # pixels per unit, focal length in pixels, height at screen centre: the live blocks use the same numbers
cam = bpy.data.cameras.new('c'); co = bpy.data.objects.new('c', cam); sc.collection.objects.link(co); sc.camera = co; cam.sensor_width = 36; cam.lens = F/480*36; D = F/Q*K; tg = Vector((0, 0, TY*K))
def aim(yaw, pitch=6):
    a, b = math.radians(yaw), math.radians(pitch); co.location = tg+Vector((math.sin(a)*math.cos(b), -math.cos(a)*math.cos(b), math.sin(b)))*D; co.rotation_euler = (tg-co.location).to_track_quat('-Z', 'Y').to_euler()
sc.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences
try: pr.compute_device_type = 'METAL'; pr.get_devices(); gpu = [x for x in pr.devices if x.type != 'CPU']; [setattr(x, 'use', x.type != 'CPU' or not gpu) for x in pr.devices]; sc.cycles.device = 'GPU'   # the processor only if there is no GPU
except Exception as e: print('CPU fallback', e)
sc.cycles.samples = samples; sc.cycles.use_denoising = os.environ.get('DENOISE', '1') == '1'; sc.cycles.seed = 5; sc.render.resolution_x = sc.render.resolution_y = SIZE; sc.cycles_curves.shape = 'RIBBONS'; sc.render.film_transparent = True; sc.cycles.max_bounces = 8
sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'; sc.render.use_persistent_data = True; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
def pixels(path):
    im = bpy.data.images.load(path); a = np.empty(480*480*4, 'f'); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(480, 480, 4)
def save(a, path):
    im = bpy.data.images.new('o', 480, 480, alpha=True); im.pixels.foreach_set(a.astype('f').ravel()); im.filepath_raw = path+'.part.png'; im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im); os.replace(path+'.part.png', path)
HEAD = J['W'][:, [rig.IX[n] for n in ('head', 'jaw', 'earL', 'earR', 'tipL', 'tipR')]].sum(1) > .55
def spots(p, yaw=0, pitch=6):
    """Points as dots on the 480 screen, row 0 at the bottom."""
    x, y, z = ((p-[0, TY, 0])*Q).T; a, b = math.radians(yaw), math.radians(pitch); x, z = x*math.cos(a)-z*math.sin(a), x*math.sin(a)+z*math.cos(a); y, z = y*math.cos(b)-z*math.sin(b), y*math.sin(b)+z*math.cos(b); k = F/(F-z); m = np.zeros((480, 480)); m[np.clip(240+y*k, 0, 479).astype(int), np.clip(240+x*k, 0, 479).astype(int)] = 1; return m
def blur(q, n):
    for ax in (0, 1): q = sum(np.roll(q, i, ax) for i in range(-n, n+1))/(2*n+1)
    return q
def merge(path, base, m):
    """Picture `path` where m is 1, the base picture bit for bit where it is 0."""
    a, b = pixels(path), pixels(base); p = lambda q: np.concatenate([q[..., :3]*q[..., 3:], q[..., 3:]], -1); m = m[..., None]; q = p(a)*m+p(b)*(1-m); q = np.concatenate([q[..., :3]/np.maximum(q[..., 3:], 1e-4), q[..., 3:]], -1); save(np.where(m > .004, q, b), path)
def head_mask(P):
    """Where her head is in the front view, from the hairs that ride on it."""
    x, y, z = ((P[HEAD]-[0, TY, 0])*Q).reshape(-1, 3).T; c, s_ = math.cos(math.radians(6)), math.sin(math.radians(6)); y, z = y*c-z*s_, y*s_+z*c; k = F/(F-z); u, v = np.clip(240+x*k, 0, 479).astype(int), np.clip(240+y*k, 0, 479).astype(int); m = np.zeros((480, 480)); m[v, u] = 1; return m
RESTING = rig.strands(J['P'], J['W'], {}, None, J['kind'] == 3)   # with her ears where they rest
def keep_body(path, P):
    """Head moves are drawn over the neutral picture, so whatever the head never covered is exactly that picture."""
    a, b = pixels(path), pixels(f'{out}/real_body_0_0.png'); p = lambda q: np.concatenate([q[..., :3]*q[..., 3:], q[..., 3:]], -1)
    def blur(q, n):
        for ax in (0, 1): q = sum(np.roll(q, i, ax) for i in range(-n, n+1))/(2*n+1)
        return q
    m = np.maximum(head_mask(P), head_mask(RESTING))
    if dog.NECK: m = np.maximum(m, blur(m, dog.NECK) > 0)
    m = smooth(blur(np.maximum(m, SNACK), 5), .0, .02); d = np.abs(p(a)-p(b)).max(-1); d[d < .02] = 0; m = (m*smooth(blur(blur(d, 9), 5), .0004, .003))[..., None]
    q = p(a)*m+p(b)*(1-m); q = np.concatenate([q[..., :3]/np.maximum(q[..., 3:], 1e-4), q[..., 3:]], -1); save(np.where(m > .004, q, b), path)
def shoot(path):
    """Render large, then average down to 480: finer hair than one small render for the same time."""
    big = path+'.big.png'; sc.render.filepath = big; bpy.ops.render.render(write_still=True); k = SIZE//480
    if k == 1: os.replace(big, path); return
    os.environ.get('KEEP') and __import__('shutil').copy(big, path[:-4]+'_big.PNG'); im = bpy.data.images.load(big); a = np.empty(SIZE*SIZE*4, 'f'); im.pixels.foreach_get(a); bpy.data.images.remove(im); os.remove(big); a = a.reshape(480, k, 480, k, 4).copy(); al = a[..., 3:]; rgb = (a[..., :3]*al).mean((1, 3)); al = al.mean((1, 3)); a = np.concatenate([rgb/np.maximum(al, 1e-4), al], -1)
    save(a, path)
os.makedirs(out, exist_ok=True)
for j in jobs:
    j, _, stem = j.partition('='); kind, *v = j.split(':'); path = f"{out}/{stem or 'real_'+kind+'_'+'_'.join(v)}.png"; t1 = time.time()
    if os.path.exists(path) and not os.environ.get('FORCE'): continue
    if kind == 'eyes': path = f'{out}/eyes_{v[0]}.png'
    v = [rig.number(x) for x in v]; tail_ = False; body_ = kind != 'tail'
    if kind == 'eyes': pose, lag, yaw, pitch = {'open': v[0]/100}, None, 0, 6   # test of the lids
    else: pose, lag, tail_, yaw, pitch = rig.job(kind, *v)
    HP = put(pose, lag); aim(yaw, pitch); carry(pose.get('light', (0, 0, 0)))
    for o in [coatH.o, lidH.o, nz_.o, claw.o, pads.o, tongue.o]+[m.o for m in eyes+lids]+[skins[p].o for p in ('body', 'arm', 'hip')]: o.hide_render = not body_
    snack.o.hide_render |= not body_; lick.o.hide_render = not put.licks; tongue.o.hide_render |= put.licks; shinH.o.hide_render = not (body_ and put.shins)
    for o in (tailH.o, skins['tail'].o): o.hide_render = not tail_
    sc.render.use_border = kind == 'blink'
    if kind == 'blink':  # only the eyes are rendered; the rest is the body picture
        now = put.lids; put({}); m = smooth(blur(np.maximum(spots(now, yaw), spots(put.lids, yaw)), 3), .0, .25); put(pose); ys, xs = np.nonzero(m); sc.render.border_min_x, sc.render.border_max_x, sc.render.border_min_y, sc.render.border_max_y = (xs.min()-8)/480, (xs.max()+9)/480, (ys.min()-8)/480, (ys.max()+9)/480
    shoot(path)
    if kind == 'blink': merge(path, f'{out}/real_body_{yaw}_0.png', m)
    if (kind == 'watch' or kind == 'clip' and v[0] in rig.HEAD_ONLY) and os.path.exists(f'{out}/real_body_0_0.png'):
        at = pose.get('treat'); SNACK = np.zeros((480, 480))
        if at: v_ = (np.array(at[0])-[0, TY, 0])*Q; i, k = int(240+v_[1]*1.1), int(240+v_[0]*1.1); SNACK[max(0, i-26):i+26, k-26:k+26] = 1
        keep_body(path, HP)
    say('DONE', j, round(time.time()-t1, 1))
