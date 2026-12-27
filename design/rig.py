"""Lebu's skeleton: bones, skin weights and posing. Plain numpy, so it runs inside and outside Blender.
Model units (x her left, y up, z to the viewer). A rotation is x y z in degrees, applied x first, as mat3_euler() in vec.h."""
import math
import numpy as np
from model import dog

# bone: (parent, pivot). L is her own left, x > 0.
BONES = {'root': (None, (0, 5, -1.5)), 'spine': ('root', (0, 3.5, -1)), 'chest': ('spine', (0, 9.5, -.6)), 'head': ('chest', (0, 15.0, .2)), 'jaw': ('head', (0, 17.4, 3.2))}
for _s, _n in ((1, 'L'), (-1, 'R')):
    BONES['ear'+_n] = ('head', (_s*5.4, 24.0, 0)); BONES['tip'+_n] = ('ear'+_n, (_s*8.0, 26.6, -.4))
    BONES['arm'+_n] = ('chest', (_s*2.7, 9.0, 2.6)); BONES['elb'+_n] = ('arm'+_n, (_s*2.55, 5.4, 3.0)); BONES['paw'+_n] = ('elb'+_n, (_s*2.6, 1.9, 4.0))
    BONES['hip'+_n] = ('root', (_s*4.0, 5.2, -2.0)); BONES['foot'+_n] = ('hip'+_n, (_s*5.3, 1.3, .8))
BONES['tail0'] = ('root', (5.0, 3.6, -5)); BONES['tail1'] = ('tail0', (8.6, 6.4, -5.3)); BONES['tail2'] = ('tail1', (10.2, 10.9, -5.3))
NAMES = list(BONES); IX = {n: i for i, n in enumerate(NAMES)}

def smooth(v, a, b):
    t = np.clip((v-a)/(b-a), 0, 1); return t*t*(3-2*t)
def euler(r):
    """Rz Ry Rx from degrees; a ready-made matrix passes through."""
    if np.ndim(r) == 2: return r
    a, b, c = (math.radians(v) for v in r); ca, sa, cb, sb, cc, sc = math.cos(a), math.sin(a), math.cos(b), math.sin(b), math.cos(c), math.sin(c)
    return np.array([[cc*cb, cc*sb*sa-sc*ca, cc*sb*ca+sc*sa], [sc*cb, sc*sb*sa+cc*ca, sc*sb*ca-cc*sa], [-sb, cb*sa, cb*ca]])

def lip_line(x):
    """Height of the fold between her lips, as in lips() in model.py."""
    a = np.minimum(np.abs(x)/1.6, 1.1); return 17.0-.05*np.sin(np.minimum(1, a)*math.pi)+0.18*a*a
def weights(P, part):
    """Rest points (n,3) and the mesh they belong to: 'body', 'arm', 'hip' or 'tail' -> (n, bones)."""
    x, y, z = P.T; W = np.zeros((len(P), len(NAMES))); left = x > 0
    if part == 'body':
        h = smooth(y, 13.5, 17.5); c = smooth(y, 8.5, 12.5); s = smooth(y, 3.5, 11.5)
        e = np.where(np.abs(x) > 4.4, smooth(np.abs(x)*.66+y*.75, 21.6, 24.0), 0)*smooth(y, 20.5, 22.5); t = smooth(np.abs(x)*.66+y*.75, 24.2, 27.6)
        for n, m in (('L', left), ('R', ~left)):
            W[:, IX['ear'+n]] = h*e*(1-t)*m; W[:, IX['tip'+n]] = h*e*t*m
        j = (y < lip_line(x))*smooth(y, 14.9, 15.9)*smooth(z, 3.4, 5.0)*smooth(np.abs(x), 1.95, .55); W[:, IX['jaw']] = h*(1-e)*j; W[:, IX['head']] = h*(1-e)*(1-j); W[:, IX['chest']] = (1-h)*c; W[:, IX['spine']] = (1-h)*(1-c)*s; W[:, IX['root']] = (1-h)*(1-c)*(1-s)
    elif part == 'arm':
        e = smooth(y, 6.6, 4.2); p = smooth(y, 2.7, 1.3)
        for n, m in (('L', left), ('R', ~left)): W[:, IX['arm'+n]] = (1-e)*m; W[:, IX['elb'+n]] = e*(1-p)*m; W[:, IX['paw'+n]] = e*p*m
    elif part == 'hip':
        f = smooth(z-y*.55, -.4, 1.6)*smooth(y, 3.4, 1.9)
        for n, m in (('L', left), ('R', ~left)): W[:, IX['hip'+n]] = (1-f)*m; W[:, IX['foot'+n]] = f*m
    else:
        a = smooth(y, 4.6, 8.0); b = smooth(y, 9.2, 12.6); W[:, IX['tail0']] = 1-a; W[:, IX['tail1']] = a*(1-b); W[:, IX['tail2']] = a*b
    return W

# how her ears hang when nothing is on her mind; every pose turns them from here
REST = dog.EARS
def matrices(pose):
    """pose: {bone: (rx, ry, rz)}, optional 'pos' and '<bone>_t' offsets in the parent's frame -> {bone: (R, t)} acting on rest points."""
    M = {}
    for n, (par, pv) in BONES.items():
        R = euler(pose.get(n, (0, 0, 0)))@euler(REST.get(n, (0, 0, 0))); pv = np.array(pv, float); off = np.array(pose.get('pos' if n == 'root' else n+'_t', (0, 0, 0)), float); t = pv+off-R@pv
        if par: A, b = M[par]; R, t = A@R, A@t+b
        M[n] = (R, t)
    return M
def between(a, b):
    """Smallest rotation that turns a towards b."""
    a, b = a/np.linalg.norm(a), b/np.linalg.norm(b); v = np.cross(a, b); c = a@b; X = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); return np.eye(3)+X+X@X/(1+c)
def reach(pose, side, at=None, turn=(0, 0, 0)):
    """Put a front paw at a world position (its rest place if None) and bend the elbow to suit. side 'L' or 'R'."""
    S, E, W = (np.array(BONES[n+side][1], float) for n in ('arm', 'elb', 'paw')); C, c = matrices({k: v for k, v in pose.items() if k[-1:] != side})['chest']; at = W if at is None else np.array(at, float); d = C.T@(at-c)-S-np.array(pose.get('arm'+side+'_t', (0, 0, 0)), float); a, b = E-S, W-E; lo, hi = -150., math.degrees(math.atan2(a[2], a[1])-math.atan2(b[2], b[1]))   # from folded to straight
    for _ in range(30):  # elbow angle that makes the leg as long as it has to be
        m = (lo+hi)/2; lo, hi = (lo, m) if np.linalg.norm(a+euler((m, 0, 0))@b) > np.linalg.norm(d) else (m, hi)
    Re = euler(((lo+hi)/2, 0, 0)); v = a+Re@b; Ra = between(v, d); short = d-Ra@v; pose['arm'+side], pose['elb'+side] = Ra, Re; pose['paw'+side] = (C@Ra@Re).T@euler(turn); pose['paw'+side+'_t'] = (Ra@Re).T@short; return pose
def _quat(R):
    w = math.sqrt(max(0, 1+R[0, 0]+R[1, 1]+R[2, 2]))/2; x = math.sqrt(max(0, 1+R[0, 0]-R[1, 1]-R[2, 2]))/2; y = math.sqrt(max(0, 1-R[0, 0]+R[1, 1]-R[2, 2]))/2; z = math.sqrt(max(0, 1-R[0, 0]-R[1, 1]+R[2, 2]))/2
    q = np.array([w, math.copysign(x, R[2, 1]-R[1, 2]), math.copysign(y, R[0, 2]-R[2, 0]), math.copysign(z, R[1, 0]-R[0, 1])]); return q/np.linalg.norm(q)
def qmul(a, b):
    w, x, y, z = a.T if a.ndim > 1 else a; W, X, Y, Z = b.T if b.ndim > 1 else b
    return np.stack([w*W-x*X-y*Y-z*Z, w*X+x*W+y*Z-z*Y, w*Y-x*Z+y*W+z*X, w*Z+x*Y-y*X+z*W], -1)
def _x(p, q): return p[0]*q[1]-p[1]*q[0]-p[2]*q[3]+p[3]*q[2]   # which way round the x axis q is turned from p
def blend(W, pose):
    """Dual quaternion blend, so joints bend without collapsing. -> R (n,3,3), t (n,3)
    'round' in a pose: joints that bend forwards over the top, past half a turn, where the shorter way would twist the skin inside out."""
    M = matrices(pose); Q = np.array([_quat(M[n][0]) for n in NAMES])
    for n, (par, _) in BONES.items():  # keep neighbours on the same side of the sphere
        if par and (Q[IX[n]]@Q[IX[par]] < 0 if n not in pose.get('round', ()) else _x(Q[IX[par]], Q[IX[n]]) < 0): Q[IX[n]] *= -1
    D = np.array([.5*qmul(np.array([0, *M[n][1]]), Q[IX[n]]) for n in NAMES]); q = W@Q; d = W@D; l = np.linalg.norm(q, axis=1, keepdims=True); q /= l; d /= l
    w, x, y, z = q.T
    R = np.stack([1-2*(y*y+z*z), 2*(x*y-w*z), 2*(x*z+w*y), 2*(x*y+w*z), 1-2*(x*x+z*z), 2*(y*z-w*x), 2*(x*z-w*y), 2*(y*z+w*x), 1-2*(x*x+y*y)], -1).reshape(-1, 3, 3)
    c = q*[1, -1, -1, -1]; t = 2*qmul(d, c)[:, 1:]; return R, t

def floor(v):
    """Whatever would go through the floor is pressed flat on it."""
    v[..., 1] = np.where(v[..., 1] < .12, .12+.02*np.maximum(v[..., 1], -4), v[..., 1]); return v
def strands(P0, W, pose, lag=None, stiff=None, ground=True):
    """Move hairs with the skin under them. lag is the pose the fur still remembers: long tips trail behind, and hang towards the floor."""
    unit = lambda v: v/np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True)); R, t = blend(W, pose); P = np.einsum('nij,nsj->nsi', R, P0)+t[:, None]; n = P0.shape[1]; s = np.linspace(0, 1, n); ln = np.linalg.norm(np.diff(P0, axis=1), axis=2)
    soft = np.clip((ln.sum(1)-1.0)/5, 0, 1); soft = soft if stiff is None else soft*~stiff; hang = R[:, 1, 1]  # 1 where she is upright, as the rest shape already hangs
    if lag is not None or hang.min() < .97:
        Q = P.copy()
        if lag is not None: Rl, tl = blend(W, lag); Q += (np.einsum('nij,nsj->nsi', Rl, P0)+tl[:, None]-P)*(soft[:, None]*1.3*s**1.5)[..., None]
        g = np.array([0, -1, 0])-np.einsum('nij,j->ni', R, [0, -1, 0]); g *= (smooth(np.linalg.norm(g, axis=1), .15, .5)*soft*.95)[:, None]; g *= np.minimum(1, .85/np.maximum(1e-6, np.linalg.norm(g, axis=1)))[:, None]
        d = unit(np.diff(Q, axis=1)+g[:, None]*(ln[..., None]*np.linspace(.35, 1, n-1)[None, :, None])); Q[:, 0] = P[:, 0]; Q[:, 1:] = P[:, :1]+np.cumsum(d*ln[..., None], 1); P = Q
    if ground: P[..., 1] = np.maximum(P[..., 1], .04+.02*np.abs(P[..., 0]%.5))
    return P

def lean(side, height):
    """Leaning into a hand; lean_carry() in the app uses the same numbers. side -4..4, height -1..1."""
    u, h = side/4, height
    p = {'spine': (2-3*h, 7*u, -8*u), 'head': (2-13*h, 15*u, -9*u), 'open': 0, 'happy': 1, 'earL': (-8, 14, -17+9*u), 'earR': (-8, -14, 17+9*u), 'tipL': (-3, 4, -6), 'tipR': (-3, -4, 6)}; return reach(reach(p, 'L'), 'R')
def wag(a): return {'tail0': (0, 0, -.55*a), 'tail1': (0, 0, -.35*a), 'tail2': (0, 0, -.35*a)}

# ---------- the same pose for the blocks: 30 numbers in the order and sense of pose.h ----------
BENDY = {2: 11., 3: 11., 4: 13.}; BPIV = np.array([[0, 11, 0], [0, 15, .2], [5.4, 24, 0], [-5.4, 24, 0], [5, 3.6, -5], [2.4, 9, 3.2], [-2.4, 9, 3.2], [4.2, 4.4, -1], [-4.2, 4.4, -1]], float)
_BL = None
def _ear_weights(P):
    W = weights(P, 'body')
    for s, n in ((1, 'L'), (-1, 'R')): w = np.zeros(len(NAMES)); w[IX['ear'+n]] = 1; W[(P[:, 0]*s > 0) & (P[:, 1] < 23)] = w   # ear blocks below the root hang from it
    return W
def _unrest(P):
    """Where points of her resting ears were before REST turned them, and their weights."""
    if _HUNG is not None:
        Q, src = _HUNG; B = np.concatenate([src[((p[:, None]-Q[None])**2).sum(2).argmin(1)] for p in np.array_split(P, max(1, len(P)//200))]); return B, _ear_weights(B)
    B = P.copy()
    for _ in range(12): W = _ear_weights(B); R, t = blend(W, {}); B = np.einsum('nji,nj->ni', R, P-t)
    return B, W
def ear_blocks(what):
    """{(x, y, z): (limb, height before resting)} for the cells her resting ears fill. what(x, y, z) gives the limb at a point of the model, 0 outside."""
    C = np.array([(x, y, z) for x in range(-17, 18) for y in range(8, 34) for z in range(-7, 5) if abs(x) > 4])
    if max(abs(r[2]) for r in REST.values()) > 45: return _hung_blocks(what, C)
    B, _ = _unrest(C+[0, .5, 0]); out = {}
    for c, b in zip(C.tolist(), B.tolist()):
        l = what(*b)
        if l in (2, 3): out[tuple(c)] = (l, b[1])
    return out
_HUNG = None
def _hung_blocks(what, C):
    """Ears that hang a long way from where they were modelled: too far to work backwards from the cells, so points all through them are sent forwards."""
    global _HUNG
    S = np.array([(s*x, y, z) for s in (1, -1) for x in np.arange(3.6, 15, .4) for y in np.arange(18, 34, .4) for z in np.arange(-4, 3.2, .4)]); S = S[np.isin([what(*p) for p in S.tolist()], (2, 3))]
    R, t = blend(_ear_weights(S), {}); Q = np.einsum('nij,nj->ni', R, S)+t; _HUNG = Q, S; out = {}; cells = {tuple(c) for c in C.tolist()}
    for q, s in zip(np.round(Q-[0, .5, 0]).astype(int).tolist(), S.tolist()):
        if tuple(q) in cells and tuple(q) not in out: out[tuple(q)] = (what(*s), 0)     # 0: all of the ear is in the colour of ear hair
    return out
def _blocks():
    global _BL
    if _BL is None:
        from model import blocks
        b = np.array(blocks('real'), float); P = b[:, :3]+[0, .5, 0]; L = b[:, 4].astype(int); W = np.zeros((len(P), len(NAMES))); bind = P.copy()
        for part, ls in (('body', (0, 1)), ('tail', (4,)), ('arm', (5, 6)), ('hip', (7, 8))): k = np.isin(L, ls); W[k] = weights(P[k], part)
        k = (L == 2) | (L == 3); bind[k], W[k] = _unrest(P[k]); _BL = P, L, W, bind
    return _BL
def _tom(r): return euler([math.degrees(v) for v in r])
def _toe(R): return np.array([math.atan2(R[2, 1], R[2, 2]), math.asin(max(-1, min(1, -R[2, 0]))), math.atan2(R[1, 0], R[0, 0])])
def _kabsch(a, b):
    u, _, vt = np.linalg.svd(b.T@a); return u@np.diag([1, 1, np.linalg.det(u@vt)])@vt
def _limb(P, l, r):
    """bend() of the app: turn a limb about its pivot; ears and tail bend along their length."""
    e = P-BPIV[l]
    if l not in BENDY: return e@_tom(r).T+BPIV[l]
    t = np.minimum(1.25, np.linalg.norm(e, axis=1)/BENDY[l])[:, None]*r; a, b, c = np.cos(t).T, np.sin(t).T, None; (ca, cb, cc), (sa, sb, sc) = a, b; x, y, z = e.T; y, z = y*ca-z*sa, y*sa+z*ca; x, z = x*cb+z*sb, -x*sb+z*cb; x, y = x*cc-y*sc, x*sc+y*cc; return np.stack([x, y, z], -1)+BPIV[l]
def place(j):
    """Block centres for 30 joint numbers, as the app places them."""
    P, L, _, _ = _blocks(); j = np.array(j, float); pos, r = j[:3], j[3:].reshape(9, 3); q = P.copy()
    for l in range(1, 9): k = L == l; q[k] = _limb(P[k], l, r[l])
    k = (L == 2) | (L == 3); q[k] = _limb(q[k], 1, r[1]); return (q-BPIV[0])@_tom(r[0]).T+BPIV[0]+pos
def joints(pose):
    P, L, W, B = _blocks(); R, t = blend(W, pose); T = np.einsum('nij,nj->ni', R, B)+t; r = np.zeros((9, 3)); k0 = L == 0; w = np.where(L == 0, .7, np.where(L == 1, 1.3, .15)); A = _kabsch(P[k0]-P[k0].mean(0), T[k0]-T[k0].mean(0)); b = T[k0].mean(0)-A@P[k0].mean(0)
    for _ in range(12):
        q = P.copy(); loc = (T-b)@A   # where each block should be, seen from the body
        for l in (1, 4, 5, 6, 7, 8, 2, 3):
            k = L == l; goal = loc[k]
            if l in (2, 3): goal = (goal-BPIV[1])@_tom(r[1])+BPIV[1]
            if l not in BENDY: r[l] = _toe(_kabsch(P[k]-BPIV[l], goal-BPIV[l]))
            else:
                for _ in range(4):
                    f = _limb(P[k], l, r[l]); J_ = np.stack([(_limb(P[k], l, r[l]+1e-3*np.eye(3)[i])-f).ravel()/1e-3 for i in range(3)], 1); r[l] += np.clip(np.linalg.solve(J_.T@J_+1e-2*np.eye(3), J_.T@(goal-f).ravel()), -.6, .6)
            q[k] = _limb(P[k], l, r[l])
            if l in (2, 3): q[k] = _limb(q[k], 1, r[1])
        m, n = np.average(q, 0, w), np.average(T, 0, w); A = _kabsch((q-m)*w[:, None], T-n); b = n-A@m
    pos = A@BPIV[0]+b-BPIV[0]; r[0] = _toe(A); return [round(float(v), 4) for v in (*pos, *r.ravel())]

# ---------- the moves. Times are frames at 20 a second; every curve is worked out at any moment, not only on frames ----------
def key(f, *k):
    """Ease through (frame, value) pairs; values may be tuples."""
    k = sorted(k, key=lambda e: e[0]); f = min(max(f, k[0][0]), k[-1][0])
    for (a, u), (b, v) in zip(k, k[1:]):
        if f <= b: t = (f-a)/(b-a); t = t*t*(3-2*t); return np.array(u, float)*(1-t)+np.array(v, float)*t
    return np.array(k[-1][1], float)
def flow_key(f, *k):
    """Like key(), but the curve runs through the middle keys without stopping."""
    T = [e[0] for e in k]; V = np.array([np.atleast_1d(e[1]) for e in k], float); f = min(max(f, T[0]), T[-1]); i = max(0, min(len(T)-2, int(np.searchsorted(T, f, 'right'))-1)); h = T[i+1]-T[i]; t = (f-T[i])/h
    m = lambda j: np.zeros_like(V[0]) if j in (0, len(T)-1) else np.where((V[j]-V[j-1])*(V[j+1]-V[j]) > 0, (V[j+1]-V[j-1])/(T[j+1]-T[j-1]), 0)
    out = V[i]*(2*t**3-3*t**2+1)+m(i)*h*(t**3-2*t**2+t)+V[i+1]*(3*t**2-2*t**3)+m(i+1)*h*(t**3-t**2); return out if len(out) > 1 else float(out[0])
def blinks(f, *at):
    """Eyes shut at each time in `at`, two frames down and three up."""
    return min([1.]+[1-float(key(f, (a-1.6, 0), (a-.3, 1), (a+.4, 1), (a+2.4, 0))) for a in at])
def mix(a, b, t):
    """Between two poses. Matrices are blended as quaternions."""
    out = {}
    for k in set(a) | set(b):
        d = 1. if k == 'open' else 0. if k == 'happy' else (0, 0) if k == 'gaze' else (0, 0, 0); u, v = a.get(k, d), b.get(k, d)
        if np.ndim(u) == 2 or np.ndim(v) == 2:
            p, q = _quat(euler(u)), _quat(euler(v)); q = -q if p@q < 0 else q; w = p*(1-t)+q*t; w, x, y, z = w/np.linalg.norm(w); out[k] = np.array([[1-2*(y*y+z*z), 2*(x*y-w*z), 2*(x*z+w*y)], [2*(x*y+w*z), 1-2*(x*x+z*z), 2*(y*z-w*x)], [2*(x*z-w*y), 2*(y*z+w*x), 1-2*(x*x+y*y)]])
        else: r = np.array(u, float)*(1-t)+np.array(v, float)*t; out[k] = float(r) if r.ndim == 0 else tuple(r)
    return out
def look(pose, face=(0, 0, 0)):
    """Turn the head to a direction in the world, whatever the body does."""
    C = matrices(pose)['chest'][0]; pose['head'] = C.T@euler(face); return pose
def head_at(pose, centre, face):
    """Put the middle of her head at a world position, facing a direction. For poses where the neck is hidden."""
    look(pose, face); pose.pop('head_t', None); R, t = matrices(pose)['head']; C = matrices(pose)['chest'][0]; pose['head_t'] = tuple(C.T@(np.array(centre, float)-(R@np.array([0, 21.2, .6])+t))); return pose
def aim_tail(pose, *dirs):
    """Point the three parts of the tail along world directions."""
    P = matrices(pose)['root'][0]; rest = np.array([[3.6, 2.8, -.3], [1.6, 4.5, 0], [-.9, 4.4, .3]])
    for i, d in enumerate(dirs): G = between(rest[i], np.array(d, float)); pose[f'tail{i}'] = P.T@G; P = G
    return pose
def plant(pose, side, lift=(0, 0, 0), to=None, k=0., turn=0):
    """A front paw on the ground under her, wherever she has turned to; k slides it to a world position `to`."""
    y = pose.get('root', (0, 0, 0)); yaw = y[1] if np.ndim(y) == 1 else 0; p = np.array(pose.get('pos', (0, 0, 0)), float)*[1, 0, 1]; pv = np.array(BONES['root'][1])*[1, 0, 1]; at = euler((0, yaw, 0))@(np.array(BONES['paw'+side][1])-pv)+pv+p
    if to is not None: at = at*(1-k)+np.array(to, float)*k; yaw = yaw*(1-k)+turn*k
    return reach(pose, side, at+np.array(lift), (0, yaw, 0))
def step(f, a, b, h):
    """Height of a paw that steps between frames a and b."""
    t = min(1, max(0, (f-a)/(b-a))); return h*4*t*(1-t)

LIE_PAWS = {'L': (3.3, 1.75, 5.0), 'R': (-5.6, 1.75, 4.0)}
def lie_(t, lift=(0, 0)):
    """0 sitting, 1 down like a sphinx with her body trailing to one side and her head up."""
    s = t; p = {'pos': (2.4*s, -2.1*s, -7.6*s), 'root': (0, -30*s, 0), 'spine': (50*s, 0, 0), 'chest': (27*s, 0, 0), 'earL': (0, 0, -5*s), 'earR': (0, 0, 5*s), 'hipL': (0, 10*s, 0), 'hipR': (0, -10*s, 0), 'footL_t': (0, 2.1*s, 0), 'footR_t': (0, 2.1*s, 0), 'tail0': (0, 0, -13*s), 'tail1': (0, 0, -7*s), 'tail2': (0, 0, 20*s)}
    look(p, (-2*s, -2*s, 4*s)); p['head_t'] = tuple(matrices(p)['chest'][0].T@np.array([.4*s, -1.5*s, -.6*s]))
    for n, h in (('L', lift[0]), ('R', lift[1])): plant(p, n, (0, h, 0), LIE_PAWS[n], min(1, max(0, s)), -6 if n == 'L' else -14)
    return p
def LIE(): return lie_(1.)
def back_(a=-60., b=86., pos=(6.9, 1.1, -1.5), arms=1., legs=1.):
    """On her back: a rolls the belly up, b is how far she has fallen over. Paws loose."""
    p = {'pos': pos, 'root': euler((a, 0, 0))@euler((0, 0, b))}; q = {'spine': (6, 0, 4), 'chest': (4, -8, 4), 'armL': (-38, 0, 14), 'elbL': (-78, 0, 0), 'pawL': (62, 0, 0), 'armR': (-46, 0, -16), 'elbR': (-70, 0, 0), 'pawR': (70, 0, 0), 'earL': (0, 0, 6), 'earR': (0, 0, 34), 'tipL': (6, 0, 10), 'tipR': (6, 0, 12)}
    r = {'hipL': (12, 14, 16), 'hipR': (4, -16, -18), 'footL': (14, 0, 0), 'footR': (18, 0, 0), 'footL_t': (.1, 0, .5), 'footR_t': (-.1, .1, .5)}
    for d, w in ((q, arms), (r, legs)): p.update({k: tuple(np.array(v, float)*w) for k, v in d.items()})
    return p
BACK_HEAD = (-6, -34, -12); BACK_TAIL = ((.7, -.15, .5), (.45, -.05, .9), (0, .14, 1))
def BACK(): p = back_(); p.update(head=BACK_HEAD, open=.97, happy=.7); return aim_tail(p, *BACK_TAIL)
CURL_HEAD = ((-2.9, 5.9, -2.6), (1, 22, 14)); CURL_TAIL = ((-.05, -.10, 1), (-.42, -.03, .9), (-1, .06, .12))
def curl_(t, yaw, low):
    """t folds her up, low lets her down to the floor."""
    return {'pos': (3.6*t, -.8*low, -6.5*t), 'root': (0, yaw, 0), 'spine': (46*low, 16*t, 0), 'chest': (34*low, 26*t, 0)}
def CURL():
    p = curl_(1, -72, 1); p.update(open=0, happy=1, earL=(0, 0, -30), earR=(0, 0, 26), tipL=(0, 0, -16), tipR=(0, 0, 14)); head_at(p, *CURL_HEAD); aim_tail(p, *CURL_TAIL); return plant(plant(p, 'L', to=(-7.5, 1.5, 1.0), k=1, turn=30), 'R', to=(-10.5, 1.5, -1.5), k=1, turn=10)
HOLDS = {'lie': LIE, 'back': BACK, 'curl': CURL}

# head only
def tilt(f):
    z = flow_key(f, (0, 0), (2, 4), (6, -20), (8, -15.5), (12.5, -17), (15.4, 3), (17, 0)); u = flow_key(f, (0, 0), (2.5, .2), (5.5, 1.15), (8, 1), (12.5, 1), (17, 0))
    return {'head': (-5*u, -5*u, z), 'head_t': (0, .35*u, .4*u), 'earL': (6*u, 0, 11*u), 'earR': (6*u, 0, -11*u), 'open': (1+.13*u)*blinks(f, 13.8), 'gaze': (3*u, 2*u)}
def ear(side):
    s = 1 if side == 'L' else -1
    def fn(f): a = flow_key(f, (0, 0), (1, -26), (2, -34), (3, 13), (4, -7), (5, 0)); b = flow_key(f, (0, 0), (1, -8), (2, -38), (3, -16), (4, 14), (5, 0)); c = flow_key(f, (0, 0), (2, 1), (5, 0)); return {'ear'+side: (-.45*a, .5*s*a, s*a), 'tip'+side: (-.3*b, .4*s*b, s*b), 'head': (.6*c, 0, -s*1.6*c), 'open': 1-.18*c}
    return fn
def sneeze(f):
    b = flow_key(f, (0, 0), (2.5, .45), (3.6, .35), (6, 1), (7.4, 1.08), (8.6, 0), (17, 0)); x = flow_key(f, (0, 0), (2.5, -6), (3.6, -4.5), (7.2, -15), (8.8, 23), (10.2, 10), (12, 4), (17, 0)); e = float(key(f, (8.8, 0), (10, 1), (13.4, .8), (16.2, 0))); w = 2*math.pi*(f-8.8)/2.9
    o = float(key(f, (0, 1), (2.5, .8), (6.8, .3), (8, 0), (13, 0), (14.6, 1), (15.4, 1), (15.9, .35), (17, 1)))
    return {'head': (x, 15*e*math.sin(w), 11*e*math.sin(w+.5)), 'head_t': (0, .3*b-.5*float(key(f, (7.4, 0), (8.8, 1), (11, 0))), -.5*b+1.0*float(key(f, (7.4, 0), (8.8, 1), (11.5, 0)))), 'earL': (-10*b, 0, -16*b), 'earR': (-10*b, 0, 16*b), 'jaw': (float(key(f, (4, 0), (7, 7), (8.4, 10), (10, 0))), 0, 0), 'open': o}
def treat(f):
    x = flow_key(f, (0, 0), (2.4, -17), (3.6, -15), (5, -25), (6.3, 9), (8, 2), (15, 0)); u = flow_key(f, (0, 0), (2.4, 1), (5, 1), (7, 0), (15, 0)); j = float(key(f, (0, 0), (3, 4), (4.7, 19), (5.7, 0))); c = float(key(f, (6.5, 0), (7.6, 1), (12.4, .8), (14, 0))); s = math.sin(2*math.pi*(f-6.5)/2.35)
    q = f/5.0; p = {'head': (x+2.4*c*s, 3*c*math.sin(1.35*(f-6.5)), 4*c*math.sin(.67*(f-6.5))), 'head_t': (0, flow_key(f, (0, 0), (3.4, -.3), (5, 1.3), (6.5, -.4), (8, 0), (15, 0)), .5*u), 'jaw': (max(0, j+c*(3.5+3.5*s)), 0, 0), 'gaze': (0, 16*u), 'open': min(1.1, 1+.1*u)*(1-.06*float(key(f, (5.8, 0), (7.4, 1), (12.6, 1), (14.4, 0)))), 'happy': c, 'earL': (9*u, -4*u, 27*u), 'earR': (9*u, 4*u, -27*u), 'tipL': (4*u, 0, 8*u), 'tipR': (4*u, 0, -8*u)}
    if 1 <= f < 5.6: R, t = matrices(p)['head'] if f > 4.9 else matrices({'head': (-25, 0, 0), 'head_t': (0, 1.3, .5)})['head']; m = R@np.array([0, 16.75, 7.7])+t; q = min(1, q); p['treat'] = ((m[0]+.8*(1-q), m[1]+17*(1-q*q), m[2]+1.0*(1-q)), (60*(1-q)*5, 0, 70*(1-q)*5))
    return p
def glance(f):
    g = float(key(f, (0, 0), (1.8, 1), (6.6, 1), (8.6, 0))); h = flow_key(f, (0, 0), (1.2, -.05), (4, 1.1), (5, 1), (7, 1), (10.2, -.06), (11, 0)); return {'gaze': (24*g, 2*g), 'head': (-1.5*h, 15*h, 3*h), 'open': blinks(f, 7.6), 'earL': (0, -8*h, 3*h), 'earR': (0, -8*h, 3*h)}
# whole body
def paw(f):
    w = flow_key(f, (0, 0), (3, 1.15), (8, 1), (17, 1), (20.5, -.12), (23, 0)); u = float(key(f, (3, 0), (8, 1), (17, 1), (21, 0)))
    p = {'spine': (-1.5*w, 0, 4.5*w), 'chest': (0, -5*w, 2*w), 'pos': (-.35*w, -.15*w, 0), 'open': (1+.06*u)*blinks(f, 13)}; look(p, (-3*u+1.5*math.sin(f*.55)*u, 3*u, -8*u)); reach(p, 'R')
    at = flow_key(f, (0, (2.6, 1.9, 4.0)), (3, (2.6, 1.95, 3.9)), (5.5, (3.6, 7.0, 6.8)), (8.4, (4.9, 13.2, 7.4)), (10.2, (5.0, 11.8, 8.0)), (13, (5.0, 12.6, 7.8)), (15.6, (5.0, 11.8, 8.0)), (18, (3.9, 7.6, 7.2)), (21, (2.6, 1.8, 4.2)), (23, (2.6, 1.9, 4.0)))
    return reach(p, 'L', at, (flow_key(f, (0, 0), (3, 4), (5.5, 40), (8.6, -58), (10.4, -44), (13, -52), (15.6, -44), (18.4, 22), (21, -4), (23, 0)), 6*u, -8*u))
def spin(f):
    y = flow_key(f, (0, 0), (4.5, -20), (9, 70), (14, 190), (19, 310), (23.5, 368), (26, 358.5), (31, 360)); sp = float(key(f, (4.5, 0), (8, 1), (20, 1), (24, 0))); hop = step(f, 6, 10.6, 2.0)+step(f, 11.2, 15.8, 2.3)+step(f, 16.4, 21.4, 2.1); sq = flow_key(f, (0, 0), (4.8, 1), (7, -.25), (20, -.1), (22.6, .85), (25.4, -.2), (31, 0))
    p = {'root': (0, y, 0), 'pos': (0, hop-.55*max(0, sq), 0), 'spine': (9*sq+7*sp, 5*sp, -5*sp), 'chest': (5*sq, 9*sp, -3*sp), 'open': blinks(f, 24.5), 'happy': sp, 'tail0': (0, -20*sp, 16*sp+13*sp*math.sin(f*1.9)), 'tail1': (0, -14*sp, 9*sp*math.sin(f*1.9-.7)), 'tail2': (0, -10*sp, 9*sp*math.sin(f*1.9-1.4)), 'earL': (-6*sp, 0, -8*sp), 'earR': (-6*sp, 0, 8*sp)}
    p['head'] = (-9*sq-4*sp, float(flow_key(f, (0, 0), (3.5, -14), (7.5, 26), (18, 24), (24, -4), (31, 0))), -5*sp); k = sp*math.sin(f*1.35)
    p['hipL'] = (-12*sp*max(0, k), 0, 0); p['hipR'] = (-12*sp*max(0, -k), 0, 0); a = euler((0, y, 0)); plant(p, 'L', (0, hop*.9+1.7*sp*max(0, k), 0)); return plant(p, 'R', (0, hop*.9+1.7*sp*max(0, -k), 0))
def lie(f):
    t = flow_key(f, (0, 0), (2.5, -.05), (11.5, 1.045), (14, .985), (17, 1)); p = lie_(t, (step(f, 3, 7.5, 1.0), step(f, 6, 10.5, 1.0))); a = p['pos']; p['pos'] = (a[0], a[1]+step(f, 2.5, 8, .8), a[2]); p['open'] = blinks(f, 10.5); return p
def flop(f):
    b = flow_key(f, (0, 0), (3.5, -7), (10.5, 90), (12.5, 84), (17, 87), (25, 86)); a = flow_key(f, (0, 0), (9, 0), (16.5, -70), (19.5, -56), (25, -60)); d = float(key(f, (3.5, 0), (10.5, 1))); r = float(key(f, (9, 0), (17, 1)))
    pos = (flow_key(f, (0, 0), (3.5, -.4), (7, 6.0), (9.5, 8.6), (13, 7.6), (25, 6.9)), flow_key(f, (0, 0), (3.5, .2), (7, 1.6), (10.8, .5), (12.6, .9), (16, 1.6), (18.5, .95), (25, 1.1)), -1.5*d); wob = math.sin((f-10)*1.15)*float(key(f, (9, 0), (12, 1), (24.5, 0)))
    p = back_(a, b, pos, flow_key(f, (0, 0), (4, 0), (9, .35), (16, 1.12), (19, .95), (25, 1)), flow_key(f, (0, 0), (6, 0), (15, 1.15), (18.5, .94), (25, 1)))
    for n, k in (('armL', 1), ('armR', -1), ('hipL', -.8), ('hipR', .8)): p[n] = tuple(np.array(p[n])+[13*k*wob, 0, 0])
    if f < 8:  # still on her feet: paws stay down until she tips over
        w = 1-float(key(f, (3, 0), (7.5, 1))); q = {k: v for k, v in p.items() if k[:3] not in ('arm', 'elb', 'paw')}
        for n in 'LR': reach(q, n, np.array(BONES['paw'+n][1])+[0, .3*(1-w), 0])
        p = dict(p, **mix({k: p[k] for k in p if k[:3] in ('arm', 'elb', 'paw')}, {k: q[k] for k in q if k[:3] in ('arm', 'elb', 'paw')}, w))
    p['head'] = tuple(flow_key(f, (0, (0, 0, 0)), (3.5, (2, 12, 9)), (9, (4, -14, -22)), (13, (8, -24, -18)), (18, (-9, -38, -9)), (25, BACK_HEAD))); p['open'] = float(key(f, (0, 1), (8, 1), (10.5, .1), (13, .3), (17, .85), (21, 1), (25, .97))); p['happy'] = .7*r
    t = aim_tail({'root': p['root']}, *BACK_TAIL); t.pop('root'); return dict(p, **mix({}, t, float(key(f, (3, 0), (15, 1)))))
def rub(f):
    w = 2*math.pi*f/12; k = math.sin(3*w); p = BACK(); add = lambda n, v: p.__setitem__(n, tuple(np.array(p[n], float)+v)); add('hipR', np.array([24*k, 0, 5*k])); lag = math.sin(3*w-.9)+math.sin(.9); add('footR', np.array([20*lag, 0, 0])); add('hipL', np.array([5*math.sin(w), 0, 0])); add('head', np.array([4*math.sin(w), 6*math.sin(w), 5*(math.sin(w+.6)-math.sin(.6))]))
    add('armL', np.array([9*math.sin(2*w), 0, 0])); add('armR', np.array([-9*math.sin(2*w), 0, 0])); add('pawL', np.array([10*math.sin(2*w), 0, 0])); add('pawR', np.array([-10*math.sin(2*w), 0, 0])); add('spine', np.array([0, 3*math.sin(w), 2.5*math.sin(w)])); p['open'] = .97-.46*(1-math.cos(w)); p['happy'] = .7+.15*(1-math.cos(w)); return aim_tail(p, *BACK_TAIL)
def curl(f):
    y = flow_key(f, (0, 0), (3, -14), (8, 70), (14, 200), (19, 282), (22, 292), (26, 288)); low = flow_key(f, (0, 0), (3, .10), (8, .28), (14, .52), (21, 1.05), (24, .98), (27, 1)); t = float(key(f, (11, 0), (24, 1))); h = float(key(f, (16, 0), (26, 1))); sp = float(key(f, (3, 0), (6, 1), (17, 1), (21, 0))); k = sp*math.sin(f*1.5)
    p = curl_(t, y, low); a = p['pos']; p['pos'] = (a[0], a[1]+.35*abs(k), a[2]); ew = float(key(f, (18, 0), (29, 1))); p.update(open=float(key(f, (0, 1), (19, 1), (23, .45), (25, .55), (29, 0))), earL=(0, 0, -30*ew), earR=(0, 0, 26*ew), tipL=(0, 0, -16*ew), tipR=(0, 0, 14*ew), happy=ew)
    q = dict(p); look(q, tuple(flow_key(f, (0, (0, 0, 0)), (3, (14, -22, 0)), (8, (20, 100, 0)), (14, (22, 235, 0)), (20, (20, 340, 4)), (26, (1, 382, 14))))); q['head_t'] = (0, 0, 0); r = head_at(dict(p), CURL_HEAD[0], (1, 382, 14)); p.update(mix({'head': q['head'], 'head_t': (0, 0, 0)}, {'head': r['head'], 'head_t': r['head_t']}, h))
    tl = aim_tail({'root': p['root']}, *CURL_TAIL); up = {'tail0': (0, -16*sp, 8*sp+8*k), 'tail1': (0, -10*sp, 6*k), 'tail2': (0, -8*sp, 6*k)}; p.update({n: v for n, v in mix(up, {n: tl[n] for n in up}, float(key(f, (17, 0), (28.5, 1)))).items() if n[:4] == 'tail'})
    g = float(key(f, (15, 0), (23, 1))); return plant(plant(p, 'L', (0, 1.3*max(0, k), 0), (-7.5, 1.5, 1.0), g, 30+360*(y > 180)), 'R', (0, 1.3*max(0, -k), 0), (-10.5, 1.5, -1.5), g, 10+360*(y > 180))
# what her ears, eyes and head do as her mood changes
MOODS = {'alert': dict(earL=(10, -4, 29), earR=(10, 4, -29), tipL=(5, 0, 9), tipR=(5, 0, -9), open=1.06, head=(-3, 0, 0)),
 'unsure': dict(earL=(-14, 20, -38), earR=(8, 4, -20), tipL=(-3, 4, -7), tipR=(0, 0, -6), head=(2, 6, 5), gaze=(-9, 1)),
 'worried': dict(earL=(-19, 54, -40), earR=(-19, -54, 40), tipL=(-10, 26, -18), tipR=(-10, -26, 18), head=(7, 13, 3), head_t=(0, -.5, -.3), chest=(3, 0, 0), gaze=(-25, 5), open=1.05)}
UPRIGHT = 7.; TIPPED = 20.   # degrees of yaw: up to here her ears rest, from here one is up and one is out
def turned(yaw):
    """Her ears while the device is tipped. Its low side going right shows her at a negative yaw, so the ear on the left of the screen, her right one, is the high one."""
    t = float(smooth(abs(yaw), UPRIGHT, TIPPED)); a, u = MOODS['alert'], MOODS['unsure']
    if t == 0: return {}
    p = {'earR': a['earR'], 'tipR': a['tipR'], 'earL': u['earL'], 'tipL': u['tipL']}
    if yaw > 0: m = lambda v: (v[0], -v[1], -v[2]); p = {'earL': m(p['earR']), 'tipL': m(p['tipR']), 'earR': m(p['earL']), 'tipR': m(p['tipL'])}
    return {k: tuple(np.array(v, float)*t) for k, v in p.items()}
def _still(m):
    """The same head on a chest that has not moved, because only her head is drawn."""
    m = dict(m)
    if 'chest' in m: A, B = matrices(m), matrices({}); C, c = B['chest']; R, t = A['head']; m.pop('chest'); m['head'] = C.T@R; m['head_t'] = tuple(C.T@(R@np.array(BONES['head'][1])+t-c)-np.array(BONES['head'][1]))
    return m
def mood(name, n):
    """Rest to a mood by frame n, her ears first and her head after them, a little too far and back."""
    M_ = _still(MOODS[name]); quick = name == 'alert'
    def fn(f):
        e = flow_key(f, (0, 0), *(((1, .42), (2, 1.0), (3, 1.16), (4, .97), (5, 1)) if quick else ((1.2, .30), (3, 1.10), (4.4, .97), (6, 1)))); h = flow_key(f, (0, 0), *(((1, -.35), (3, 1.25), (5, 1)) if quick else ((1.5, .18), (4.2, 1.10), (6, 1)))); g = float(key(f, (0, 0), (2 if quick else 1.6, 1), (n, 1))); out = {}
        for k, v in M_.items():
            w = e if k[:3] in ('ear', 'tip') else g if k in ('gaze', 'open') else h; out[k] = mix({}, {k: v}, w)[k] if 0 <= w <= 1 or np.ndim(v) == 2 or k == 'open' else tuple(np.array(v, float)*w)
        if not quick: out['open'] = out.get('open', 1)*blinks(f, 1.2)   # a blink as her eyes go to it
        if f <= 0: return {}
        return M_ if f >= n else out
    return fn
def droop(f):
    """Nobody is playing with her: her ears sink out and down, then her head, her eyes grow heavy, and at the end she looks up at you."""
    e = float(key(f, (0, 0), (6, 1.05), (8, 1))); l = float(key(f, (.8, 0), (6.6, 1.05), (8, 1))); h = float(key(f, (1.2, 0), (7, 1))); g = float(key(f, (5.8, 0), (7.6, 1)))
    return {'earL': (-7*e, 10*e, -27*e), 'earR': (-10*l, -14*l, 33*l), 'tipL': (-4*e, 4*e, -12*l), 'tipR': (-4*l, -4*l, 14*l), 'head': (10*h-1.5*g, -5*h+3*g, 5*h), 'head_t': (0, -.75*h, .1*h), 'open': 1-.42*float(key(f, (.5, 0), (5.6, 1)))+.09*g, 'gaze': (-5*h+5*g, -10*h+19*g), 'happy': 0, 'arch': min(1., 2*h)}
def shake(f):
    """Like a wet dog: she drops her head and braces, the twist starts at her nose, reaches her haunches when her head is already coming back, builds, dies away, and leaves her pleased."""
    env = lambda d: float(key(f, (1.6+d, 0), (6.4+d, 1), (9.5+d, 1), (15.6+d, 0))); w = 2*math.pi*(f-2.0)/4.6; tw = lambda d: env(d*.8)*math.sin(w-2*math.pi*d/4.6)   # d frames late
    b = flow_key(f, (0, 0), (2.6, 1.1), (5, .8), (12.5, .7), (15.6, -.22), (18, .06), (21, 0)); u = float(key(f, (14.2, 0), (16.6, 1), (18.4, 1), (21, 0))); a, c, r, t = tw(0), tw(1.0), tw(2.4), tw(3.1)
    p = {'pos': (.9*r, -.35*max(0, b), .4*b), 'root': (3*b, 15*r, 9*r), 'spine': (4*b, 3*c-6*r, 4*c-5*r), 'chest': (4*b, 13*c, 7*c), 'open': min(1, 1-float(key(f, (2, 0), (3.4, 1), (13.4, 1), (15.4, 0))))*blinks(f, 18.9), 'arch': 1., 'happy': max(float(key(f, (13, 0), (16, .75), (18, .75), (21, 0))), .4*env(0)), 'jaw': (4*env(0)*abs(math.sin(w)), 0, 0),
         'tail0': (0, 10*t, 26*t), 'tail1': (0, 8*tw(3.6), 26*tw(3.6)), 'tail2': (0, 8*tw(4.1), 30*tw(4.1)), 'earL': (-6*b-6*env(0), 14*a, 26*a+8*u), 'earR': (-6*b-6*env(0), 14*a, 26*a-8*u), 'tipL': (0, 8*tw(.8), 34*tw(.8)), 'tipR': (0, 8*tw(.8), 34*tw(.8))}
    p['head'] = (13*b-6*u, 10*a, 42*a+4*u); p['head_t'] = (0, -.6*b+.3*u, .5*b); return plant(plant(p, 'L'), 'R')
def watch(x, y):
    """Something moves in front of her: x -3..3 to the right of the screen, y -1..1 up. Her eyes go first and further; her head comes after."""
    u, v = x/3, y; h = math.copysign(abs(u)**1.35, u); lift = .42+.18*max(0, v)
    p = {'gaze': (25*u, 13*v+1), 'head': (-2-15*v+1.5*abs(h), 17*h, -5.5*h), 'head_t': (.35*h, .15*v, .25), 'open': 1.05-.10*max(0, -v)}
    for n, s in (('L', 1), ('R', -1)): k = lift+.24*s*u; p['ear'+n] = tuple(np.array(MOODS['alert']['ear'+n], float)*k+np.array([0, 9*u, 0])); p['tip'+n] = tuple(np.array(MOODS['alert']['tip'+n], float)*k)
    return p
CLIPS = {'tilt': (18, tilt, False), 'earl': (6, ear('L'), False), 'earr': (6, ear('R'), False), 'sneeze': (18, sneeze, False), 'treat': (16, treat, False), 'glance': (12, glance, False), 'paw': (24, paw, False), 'spin': (32, spin, True), 'lie': (18, lie, True), 'flop': (26, flop, True), 'rub': (12, rub, True), 'curl': (32, curl, True),
 'alert': (6, mood('alert', 5), False), 'unsure': (7, mood('unsure', 6), False), 'worried': (7, mood('worried', 6), False), 'droop': (9, droop, False), 'shake': (22, shake, True)}
HELD = ('alert', 'unsure', 'worried', 'droop')   # these stay on their last frame, and their ears are already timed by hand
HEAD_ONLY = ('tilt', 'earl', 'earr', 'sneeze', 'treat', 'glance')+HELD
_SW = {}
def springs(fn, N, loops=1, fade=True, cap=None):
    """Ears and tail as springs on whatever carries them, for a move of N frames at 20 a second. -> times, {(bone, side, part): degrees}"""
    S = 8; T = np.arange(0, (N-1)*S+1)/S; M = [matrices(fn(f)) for f in T]; out = {}
    for bone, hz, zeta, turn, push in (('head', 2.7, .30, .55, 1.0), ('root', 2.0, .32, .30, .5)):
        R = [m[bone][0] for m in M]; pv = np.array(BONES['earL' if bone == 'head' else 'tail0'][1]); X = np.array([m[bone][0]@(pv*[0, 1, 1])+m[bone][1] for m in M]); w = np.zeros((len(T), 3))
        for i in range(1, len(T)): d = R[i-1].T@R[i]; w[i] = np.degrees([d[2, 1]-d[1, 2], d[0, 2]-d[2, 0], d[1, 0]-d[0, 1]])/2*S
        v = np.gradient(X, axis=0)*S; acc = np.gradient(v, axis=0)*S; al = np.gradient(w, axis=0)*S; k = np.ones(5)/5; sm = lambda q: np.stack([np.convolve(np.pad(q[:, i], 2, 'edge'), k, 'valid') for i in range(3)], 1); acc, al = sm(acc), sm(al); o = 2*math.pi*hz/20
        for s in ((1, -1) if bone == 'head' else (1,)):
            for part, soft in ((0, 1.), (1, .62)):
                a = np.zeros(3); b = np.zeros(3); A = []; oo = o*soft; d = np.array([s*.66, .75, 0]) if bone == 'head' else np.array([.5, .85, 0])
                for _ in range(loops):
                    A = []
                    for i in range(len(T)): F = -R[i].T@acc[i]; F = F if cap is None else F*cap/(cap+np.linalg.norm(F)); b = b+(-oo*oo*a-2*zeta*oo*b-turn*al[i]+push*np.cross(d, F)*2.2)/S; a = np.clip(a+b/S, -42, 42); A.append(a)
                A = np.array(A); f = (1-smooth(T, N-5, N-1))[:, None] if fade else 1; out[bone, s, part] = A*f
    return T, out
def swing(name):
    """The springs of a clip; they are at rest on its last frame."""
    if name not in _SW:
        N, fn, _ = CLIPS[name]; T, out = springs(fn, N, 3 if name == 'rub' else 1, name != 'rub'); _SW[name] = T, {k: v*0 for k, v in out.items()} if name == 'rub' else out
    return _SW[name]
def moved(name, f):
    N, fn, _ = CLIPS[name]; f = f % N if name == 'rub' else min(max(f, 0), N-1); p = dict(fn(float(f)))
    if name in HELD: return p
    T, A = swing(name); return sprung(p, T, A, f, name[3].upper() if name[:3] == 'ear' else '')
def sprung(p, T, A, f, skip=''):
    at = lambda k: np.array([np.interp(f, T, A[k][:, i]) for i in range(3)])
    for s, n in ((1, 'L'), (-1, 'R')):
        if n == skip: continue
        a, b = at(('head', s, 0)), at(('head', s, 1)); p['ear'+n] = euler(p.get('ear'+n, (0, 0, 0)))@euler(a); p['tip'+n] = euler(p.get('tip'+n, (0, 0, 0)))@euler(.8*b)
    a, b = at(('root', 1, 0)), at(('root', 1, 1))
    for n, v in (('tail0', .5*a), ('tail1', .5*b), ('tail2', .6*b)): p[n] = euler(p.get(n, (0, 0, 0)))@euler(v)
    return p
def number(x):
    try: v = float(x); return int(v) if v == int(v) else v
    except ValueError: return x
def job(kind, *v):
    """-> pose, the pose the fur remembers, tail in the picture, yaw, pitch"""
    if kind == 'body': return turned(v[0]), None, False, v[0], 6+8*v[1] if len(v) > 1 else 6
    if kind == 'blink': return dict(turned(v[0]), open=(.5, 0)[v[1]]), None, False, v[0], 6
    if kind == 'tail': return wag(v[0]), None, True, v[1], 6
    if kind == 'mood': return MOODS[v[0]], None, False, 0, 6
    if kind == 'lean': return lean(*v), None, False, 0, 6
    if kind == 'watch': return watch(*v), None, False, 0, 6
    name, n = v
    if kind == 'hold': return HOLDS[name](), None, True, n, 6
    if kind in ('near', 'hang'): import moves; return *moves.shot(kind, name, n), True, 0, 6
    N, _, tail = CLIPS[name]; late = 1.2*min(1, (N-1-n)/3) if name != 'rub' and name not in HELD else 0; p = moved(name, n); return p, moved(name, n-late) if late and n else None, tail, 0, 6
