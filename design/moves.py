"""Lebu's trip to the glass and her hanging on: the moves that carry her through the room. Frames are at 30 a second.
The glass is a flat pane GLASS units towards the lens; what comes near it is flattened on it. touch() gives the numbers of near_t in visit.h.
Everything is built by dog(): where her body is, how far she has got up from sitting, and where each paw is planted."""
import math
import numpy as np
import rig
from rig import BONES, aim_tail, blinks, euler, flow_key, head_at, key, matrices, mix, reach, smooth, step
D = 826.7/11.6; TY = 17.9; GLASS = 46.0
_c, _s = math.cos(math.radians(6)), math.sin(math.radians(6)); LENS = np.array([[1, 0, 0], [0, _c, _s], [0, -_s, _c]])   # screen axes to the room's
def to_cam(p): return (np.asarray(p, float)-[0, TY, 0])@LENS
def from_cam(c): return np.asarray(c, float)@LENS.T+[0, TY, 0]
def pixel(p): c = to_cam(p); w = 826.7/(D-c[..., 2]); return np.stack([240+c[..., 0]*w, 240-c[..., 1]*w], -1)
def on_glass(px, py, z=GLASS): w = (D-z)/826.7; return np.array([(px-240)*w, (240-py)*w, z])   # a screen pixel as a point on the pane, in screen axes
Rx, Ry, Rz = (lambda a: euler((a, 0, 0))), (lambda a: euler((0, a, 0))), (lambda a: euler((0, 0, a)))
lerp = lambda a, b, t: np.asarray(a, float)*(1-t)+np.asarray(b, float)*t
wave = lambda f, period, late=0.: math.sin(2*math.pi*(f/period-late))

# ---------- against the glass ----------
def clamp(v, g):
    c = to_cam(v); c[:, 2] = np.minimum(c[:, 2], g-.012); return from_cam(c)
def flatten(v, g, pose, w, lay=.07, hair=False, clip=True):
    """Press whatever goes through the pane flat against it. Pads spread as they take her weight."""
    c = to_cam(v)
    for n in 'LR':
        s = pose.get('spread', {}).get(n, 0)
        if s > 0: R, t = matrices(pose)['paw'+n]; m = to_cam(R@np.array(BONES['paw'+n][1])+t); k = w[:, rig.IX['paw'+n]]*smooth(c[:, 2], g-2.4, g-.1)*s; c[:, :2] += (c[:, :2]-m[:2])*k[:, None]
    if not clip: return from_cam(c)
    lay = .09+.07*np.abs(np.sin(np.arange(len(v))//6*12.9898)) if hair else lay; c[:, 2] = np.minimum(c[:, 2], g-lay); return from_cam(c)
def press_pads(v, g):
    """Pads meet the glass softly. -> points, 0..1 how hard each is squeezed"""
    c = to_cam(v); d = c[:, 2]-(g-.012); k = .05; c[:, 2] = g-.012-k*np.logaddexp(0, -d/k); return from_cam(c), smooth(d, .20, .58)

def knead(v, rest, w, pose):
    """Cheeks and lips give where nose or tongue push on the glass: outwards round a place, and along with a drag. Her eyes keep their shape."""
    k = pose.get('knead')
    if not k or not any(abs(q['push'])+abs(q['drag'][0])+abs(q['drag'][1]) > .01 for q in k): return v
    e = np.stack([np.abs(rest[:, 0])-3.45, rest[:, 1]-20.45, rest[:, 2]-5.05], -1); soft = smooth(np.linalg.norm(e, axis=1), 1.9, 3.3)*w[:, [rig.IX['head'], rig.IX['jaw']]].sum(1)*smooth(rest[:, 2], -1, 3); c = to_cam(v)
    for q in k:
        if q.get('flat', 0) > .01: go = q['flat']*soft*np.exp(-(np.linalg.norm(c[:, :2]-np.array(q['at']), axis=1)/2.5)**4)*smooth(rest[:, 2], 4.0, 6.2); c[:, 2] += np.clip(q['cap']-c[:, 2], 0, 9)*np.minimum(1, go)   # the white of her muzzle comes up level with her nose, not over it
    for q in k: d = c[:, :2]-np.array(q['at']); r_ = np.linalg.norm(d, axis=1)/q['r']; a = soft*np.exp(.5-.5*r_*r_); c[:, :2] += d/np.maximum(r_, 1e-3)[:, None]/q['r']*(q['push']*a*np.minimum(1, r_))[:, None]+np.array(q['drag'])*(soft*np.exp(-r_*r_))[:, None]
    return from_cam(c)
# ---------- one dog, however she stands ----------
SH = np.array([0, 9.0, 2.6]); HEAD = np.array([0, 21.2, .6])   # between her shoulders, and the middle of her head, sitting
def dog(q=0., at=(0, 0), y=0., yaw=0., pitch=0., roll=0., bend=(0, 0, 0), twist=0., head=(0, 0, 0), face=(0, 0, 0), paws=None, feet=None, tail=0., wag=0., mid=None, high=1., hips=0., **extra):
    """q: 0 sitting, 1 on all fours. at: where on the floor (x, z); y: how much higher her shoulders are. head: her head moved from where it would ride, in her own directions; face: where it points, in the room.
    paws, feet: {side: dict(at=(x, y, z) in her own directions from her place on the floor, or world=(x, y, z); turn=matrix or (x, y, z); lift=0)}."""
    Y = Ry(yaw); here = np.array([at[0], 0, at[1]]); sh = here+Y@np.array([0, 9.0+.5*q+y, 2.6+1.9*q])
    p = {'root': Y@Rx(37*q+pitch)@Rz(roll), 'spine': (-4*q+bend[0], bend[1], bend[2]), 'chest': (-16*q+.6*bend[0], twist+.6*bend[1], .6*bend[2])}; R, t = matrices(p)['chest']; p['pos'] = tuple(sh-(R@SH+t))
    head_at(p, sh+Y@(HEAD-SH+np.array([0, -2.6, 2.6])*q+np.array(head, float)), euler((0, yaw, 0))@euler(face) if np.ndim(face) == 1 else face)
    for i, n in ((1, 'L'), (-1, 'R')):
        w = (paws or {}).get(n, {}); a = np.array(w['world'], float) if 'world' in w else here+Y@np.array(w.get('at', (i*(2.6-.35*q), 1.9, 4.0+2.0*q)), float)
        if 'arm' in w: p['arm'+n+'_t'] = tuple(w['arm'])
        T = w.get('turn', (0, 0, 0)); reach(p, n, a+[0, w.get('lift', 0), 0], T if np.ndim(T) == 2 else Y@euler(T))
        w = (feet or {}).get(n, {}); P, b = matrices(p)['root']; H = Y@Rx(w.get('hip', hips-14*q)); p['hip'+n] = P.T@H; F = np.array(BONES['foot'+n][1], float); a = np.array(w['world'], float) if 'world' in w else here+Y@np.array(w.get('at', (i*(5.3-1.9*q), 1.3, .8-5.2*q)), float); R, t = matrices(p)['hip'+n]; T = w.get('turn', (0, 0, 0))
        p['foot'+n] = H.T@(T if np.ndim(T) == 2 else Y@euler(T)); p['foot'+n+'_t'] = tuple(R.T@(a+[0, w.get('lift', 0), 0]-(R@F+t)))
    if tail or wag:   # up over her back, waving from side to side, the tip last. mid: from the middle of her back instead of beside her, where it lies when she sits
        mid = q if mid is None else mid
        w = wag if np.ndim(wag) else (wag, wag*.9, wag*.7); up = aim_tail({'root': p['root']}, *(Y@np.array(d) for d in ((.30*(1-mid)+w[0], .9*high, -.45-.45*(1-high)), (.10+1.3*w[1], .2+.75*high, -.8+.75*high), (-.1+1.5*w[2], .5+.35*high, -.6+1.05*high)))); up.pop('root'); p.update(mix({}, up, tail)); p['tail0_t'] = tuple(Y.T@Y@np.array([-4.2, 1.0, 0])*mid*tail)
    p.update(extra, shins=1); return p
def gait(f, period, q=1., reach_=3.2, high=2.4, back=1):
    """Trotting on the spot: diagonal legs together. -> paws, feet, bob, sway"""
    P, F = {}, {}
    for i, n, ph in ((1, 'L', 0.), (-1, 'R', .5)):
        for d, k, base in ((P, ph, (i*2.05, 1.9, 5.9)), (F, ph+.5, (i*3.2, 1.3, -4.4))):
            u = (f/period+k) % 1; swing = u < .55; s = math.sin(math.pi*u/.55) if swing else 0; z = -math.cos(math.pi*u/.55) if swing else math.cos(math.pi*(u-.55)/.45); d[n] = dict(at=(base[0], base[1], base[2]+back*reach_*z), lift=high*s, turn=(48*s if d is P else 30*s, 0, 0))
    return P, F, abs(math.sin(2*math.pi*f/period+.5)), math.sin(2*math.pi*f/period)
def paw_glass(side, x, y, press=1., off=0., roll=0., tip=0.):
    """A front paw against the pane, pad to you. x, y in pixels; off: how far short of the glass; tip: toes first."""
    c = on_glass(x, y, GLASS); z = GLASS-1.9+.34*min(1., press)-off; c = np.array([c[0], c[1], z]); return dict(world=from_cam(c), turn=LENS@Rz(roll)@Rx(-90+tip), arm=((.7 if side == 'L' else -.7), 1.9, 1.0))
EARS = lambda k, m='alert': {b: tuple(np.array(rig.MOODS[m][b], float)*k) for b in ('earL', 'earR', 'tipL', 'tipR')}

# ---------- her trip to the glass ----------
PAWS = {'L': (398, 408), 'R': (84, 398)}   # where they rest on the glass, screen pixels
def close(head=(0, 0, 0), face=(0, 0, 0), push=0., drop=0., sway=0., pawL=(0, 0, 1., 0), pawR=(0, 0, 1., 0), tilt=0., **extra):
    """Standing at the glass. head: from its usual place, in screen axes and units. push: chest nearer the glass."""
    sh = from_cam((sway, -8.3-drop, 37.6+push)); hd = from_cam(np.array([0, .7, 35.6])+head); P = {}
    for n, (dx, dy, pr, off) in (('L', pawL), ('R', pawR)): x, y = PAWS[n]; P[n] = paw_glass(n, x+dx, y+dy, pr, off, -11 if n == 'L' else 11)
    e = dict(glass=GLASS, arch=1., light=(0, 0, 36.), spread={'L': .16*max(0, pawL[2]), 'R': .16*max(0, pawR[2])}, press={'L': pawL[2] if pawL[3] < .05 else 0, 'R': pawR[2] if pawR[3] < .05 else 0}); e.update(extra); p = dog(0, (sh[0], sh[2]-2.6), sh[1]-9.0, roll=tilt, paws=P, feet={n: dict(at=(i*4, -4, -1)) for i, n in ((1, 'L'), (-1, 'R'))}, tail=1, mid=1, wag=(0, -.1, .07), **e)
    return head_at(p, hd, LENS@euler(face))
SMILE = .30; REST_GLASS = dict(happy=SMILE, open=1.02, **EARS(.55))
def AT(): return close(**REST_GLASS)
def TIP(k=1.):
    """The same with the tip of her tongue out: the end of the lick, all of the look, the start of the way back."""
    p = close(jaw=(3.5*k, 0, 0), **REST_GLASS); return dict(p, tongue=blep(p, k) if k > .02 else None)
COME = 36; HIT = {'R': 27., 'L': 28.5}; JUMP = 20.   # pictures; when each front paw meets the glass; when she gathers for the jump
STEPS = {'pawL': ((2.6, 6.6), (11.2, 15.6)), 'footR': ((4.6, 8.2), (11.6, 16.0)), 'pawR': ((6.8, 11.2), (15.8, 20.2)), 'footL': ((7.2, 11.6), (16.2, 20.6))}   # when each foot is in the air: diagonal legs together, one bounce after the other
GROWS = ((0, 0), (1, .3), (2, 1.0), (3.5, 1.9), (6, 2.0), (9, 2.1), (12, 2.35), (16, 2.8), (20, 3.4), (23, 4.2), (25, 4.4), (26, 4.1), (27, 2.6), (28, 1.0), (29, .3), (30, 0), (COME-1, 0))   # by how much her face grows from picture to picture, in hundredths
_NEAR = None
def nearing(f):
    """How far towards you her face is: it grows all the way to the glass, and faster as she nears. The end is its place at the glass."""
    global _NEAR
    if _NEAR is None: t = np.arange(0, COME-1+.01, .1); g = np.cumsum([flow_key(x, *GROWS) for x in t]); a, b = HEAD[2], from_cam((0, .7, 35.6))[2]; _NEAR = t, D-(D-a)*((D-b)/(D-a))**((g-g[0])/(g[-1]-g[0]))
    return float(np.interp(f, *_NEAR))
def riding(f):
    """Up on her feet, then up at the glass -> standing 0..1, trotting 0..1, at the glass 0..1, her head from her shoulders."""
    q = float(key(f, (1.8, 0), (6.4, 1), (21.5, 1), (27, 0))); t = float(key(f, (21.4, 0), (27, 1))); go = float(key(f, (2, 0), (7, 1), (18.6, 1), (22, 0))); return q, go, t, lerp(HEAD-SH+np.array([0, -2.6, 2.4])*q*(1-t)+[0, 0, .6*go], from_cam((0, .7, 35.6))-from_cam((0, -8.3, 37.6)), t)
def ahead(f): return nearing(f)-riding(f)[3][2]-SH[2]   # and her shoulders
def stride(f, name):
    """A foot planted on the floor until it is lifted, then over to where her body will want it: nothing slides. -> its place in the room, lift, pitch"""
    i = 1 if name[-1] == 'L' else -1; front = name[0] == 'p'; at = np.array(BONES[name][1], float); half = (i*2.05, 5.2) if front else (i*3.4, -5.2); h = 2.7 if front else 2.1; lift = tip = 0.
    for n, (a, b) in enumerate(STEPS[name]):
        if f <= a: break
        u = min(1., (f-a)/(b-a)); mid = b+2.2; to = np.array([half[0], at[1], ahead(mid)+half[1]]); e = float(smooth(u, 0, 1)); at = lerp(at, to, e); lift = h*math.sin(math.pi*u)**.8; tip = (50 if front else 34)*math.sin(math.pi*min(1, u*1.25))*(1-u) if u < 1 else 0.
    return at, lift, tip
def come(f):
    """Ears up, a quick dip, and she is on her feet and on her way: bouncy steps straight at you, bigger and faster all the time, then she jumps her paws up on the glass."""
    n = COME-1
    if f <= 0: return {}
    if f >= n: return AT()
    K = lambda *k: flow_key(f, *k); E = lambda *k: float(key(f, *k)); up = EARS(K((0, 0), (1.4, .75), (2.8, 1.2), (4.6, .98), (JUMP, 1.0), (24, .8), (n, .55))); z = ahead(f); dip = K((0, 0), (1.5, 1), (3.4, 0), (n, 0))
    hop = step(f, 2.8, 7.0, 1.4)+step(f, 7.0, 11.4, 2.2)+step(f, 11.4, 15.8, 2.2)+step(f, 15.8, JUMP+.2, 1.9); q, go, t, off = riding(f); side = K((0, 0), (4.8, .8), (9.2, -1), (13.6, 1), (18, -.8), (21.4, 0), (n, 0)); m = E((27, 1), (33, 0)); s_ = E((31.6, 0), (n, 1)); low_ = E((11, 0), (12, 1), (21, 1), (22.2, 0))   # her tail kept down behind her head, or its white tip shows over her skull like a stray tuft
    A = from_cam((0, -8.3, 37.6)); y = 9.0+hop+K((0, 0), (1.5, -.75), (4.8, .9), (8, .8), (18.6, .8), (JUMP+1.2, -.1), (24, 2.2), (26, 4.6), (28, 5.5), (30, 4.1), (32.2, 4.9), (n, 4.597)); sh = np.array([.35*side*go, y, 2.6+z]); sh = sh*(1-s_)+A*s_
    off = off+[-.2*side*go, .2*hop*go-.35*dip+K((0, 0), (JUMP, 0), (21.4, -.4), (25, .5), (27.6, .35), (29.6, -.15), (32, .15), (n, 0)), .1*dip]
    face = (K((0, 0), (1.5, 4), (3.4, -7), (7, -5), (18.6, -5), (21.4, 0), (25.2, -12), (28.8, 5), (31.2, -8), (n, -6))+1.7*hop*go, 1.6*side*go+K((0, 0), (25.6, 0), (27.4, 4), (29.8, -3), (n, 0)), -5.5*side*go+K((0, 0), (JUMP, 0), (26.6, 6), (29.4, -5), (32, 1.5), (n, 0))); P, F, S, W, press = {}, {}, {}, {}, {}
    for i, s in ((1, 'L'), (-1, 'R')):
        h = HIT[s]; pr = K((h-.7, 0), (h, .8), (h+1, 1.5), (h+2.6, .8), (h+4.4, 1.05), (n, 1.)) if f > h-.7 else 0.; g = paw_glass(s, *PAWS[s], pr, 0, 11 if i < 0 else -11); at, lift, tip = stride(f, 'paw'+s); at = at+[0, lift, 0]; u = E((JUMP, 0), (22.4, 1)); r = min(1., max(0., (f-(h-6.4))/6.4)); turn_ = min(1., max(0., (f-(h-2.2))/1.9)); goal = g['world']
        low = lerp(at, [sh[0]+i*2.4, max(1.9, sh[1]-7.4), sh[2]+3.4], u); mid = np.array([goal[0]*.8, goal[1]-5.6, min(sh[2]+7.6, goal[2]-1.2)]); w0 = (1-r)**2*low+2*r*(1-r)*mid+r*r*goal; flat = Rx(104*r*(1-r)+tip*(1-u))@Ry(i*4*u)
        P[s] = dict(world=w0 if f < h else goal, turn=mix({'a': flat}, {'a': g['turn']}, turn_)['a'], arm=tuple(np.array(g['arm'])*r)); hit = E((h-.3, 0), (h+.6, 1), (h+1.6, 1), (h+4, 0)); S[s] = (.20*hit, 0, -.12*hit); W[s] = .16*min(1.25, pr); press[s] = min(1., pr) if f >= h-.1 else 0
        at, lift, tip = stride(f, 'foot'+s); k = E((21.4, 0), (26, 1)); F[s] = dict(world=lerp(at+[0, lift, 0], [i*4, sh[1]-9-4, sh[2]-2.6-1], k), turn=(tip*(1-k)+190*k*(1-k), 0, 0), hip=-14*q-10*hop*go*(1-k))
    p = dog(q, (sh[0], sh[2]-2.6-1.9*q), sh[1]-9.0-.5*q, pitch=9*dip-9*step(f, 1.8, 6.4, 1)-30*step(f, 20.8, 26.6, 1)+2.4*(hop-1)*go, roll=3.5*side*go, twist=3.5*side*go, paws=P, feet=F, tail=E((1.6, 0), (6, 1)), mid=q if f < 15 else 1, high=1-.69*low_, wag=tuple(a*wave(f, 5.6, b)*go*(1-.8*low_)+c*(1-q)*(f > 15) for a, b, c in ((.35, .1, 0), (.45, .2, -.1), (.5, .3, .07))), open=(1.02+.04*m*E((0, 0), (1.6, 1)))*blinks(f, 32.2), arch=1., happy=(SMILE+.2*m)*E((1, 0), (6, 1)), jaw=(E((3, 0), (8, 1))*13*m, 0, 0),
            glass=GLASS, spread=W, splay=S, press=press, light=(0, 0, K((0, 0), (6, 1.8), (11.2, 7.4), (15.8, 13.6), (JUMP, 20.), (26, 32), (30, 36), (n, 36))), **up)
    return head_at(p, sh+off, euler(face))
def sniff(f):
    """Two quick dabs at the glass that flatten her nose, then her eyes drop to the place she is going to lick."""
    n = 17; d = [float(key(f, (a-2.2, 0), (a, 1), (a+.7, 1), (a+2.6, 0))) for a in (4.2, 8.8)]; u = float(key(f, (0, 0), (3, 1), (10.5, 1), (13.5, .35), (n, 0))); g = float(key(f, (10.4, 0), (12.2, 1), (15.2, 1), (n, 0))); s = sum(d)
    return close(head=(.30*d[0]-.25*d[1], -.25*u+.12*s, 2.15*s), face=(2*u-2*s, 2.5*(d[0]-d[1]), 3.5*(d[1]-d[0])+2*u), push=.7*s, sniff=s+.35*u*abs(math.sin(f*1.9)), gaze=(8*g, -5*u-15*g), open=1.02-.10*u-.08*g, happy=SMILE, spread={'L': .16, 'R': .16}, **EARS(.55+.25*u+.10*s))
LICK = 60; ON, OFF = 13.6, 35.6     # her tongue is on the glass between these
def where(f):
    """Middle of the pressed tongue on the glass, pixels: slapped on low, then hauled up over her own mouth and nose to one side."""
    return flow_key(f, (12, (256, 398)), (14, (256, 438)), (16, (256, 437)), (20, (256, 433)), (22, (253, 420)), (24, (244, 386)), (28, (204, 236)), (32, (168, 164)), (33.4, (168, 158)), (35, (174, 148)), (36.2, (190, 150)))
def lick(f):
    """Aims, boops the glass with her nose, slaps her whole tongue on it, throws her head up and drags it over her own face, peels it off, and stares at you as if nothing had happened. Then a swipe over her nose."""
    n = LICK-1
    if f <= 0: return AT()
    if f >= n: return TIP()
    K = lambda *k: flow_key(f, *k); E = lambda *k: float(key(f, *k))
    head = (K((0, 0), (11, 0), (14, .35), (19.6, .35), (21, .5), (27, -.2), (31, -.15), (34.9, -.25), (36.2, .1), (37, 0), (n, 0)), K((0, 0), (5, -.85), (6.6, -.85), (8.8, -.05), (11, 0), (14, -.55), (19, -.1), (20.2, -.25), (22, .75), (24, 1.65), (27, 2.5), (31, 2.9), (34.9, 2.55), (36.2, -.3), (37, 0), (47.2, 0), (48.8, -.35), (50.6, .15), (52, 0), (n, 0)), K((0, 0), (5.4, -3.4), (6.7, -3.5), (8.4, 2.55), (9.2, 2.45), (11, 1.35), (14, -.8), (31, -1.0), (34.9, -1.2), (36.2, 1.6), (37, 1.35), (46.6, 1.35), (48.4, -.5), (52, -.3), (n, 0)))
    face = (K((0, 0), (5.4, 1), (6.7, 2), (8.4, -4), (11, -1), (14, 3), (19, 1), (20.8, 5), (28, -14), (32, -16), (34.9, -14), (36.2, 3), (37, 0), (47, 0), (49, 4), (51.4, -1), (53, 0), (n, 0)), K((0, 0), (19.6, 0), (21, 4), (28, -5), (32, -6), (34.9, -5), (36.2, 1), (37, 0), (n, 0)), K((0, 0), (19.6, 0), (21, -6), (28, 17), (32, 21), (34.9, 17), (36.2, -3), (37, 0), (51.6, 0), (55, 10), (56, 10), (n, 0)))
    ears = K((0, .55), (4.5, 1.12), (6.8, 1.18), (9.6, .35), (11.6, .95), (14, .7), (17, .35), (20, .5), (26, -.55), (32, -.70), (35.4, 1.25), (37.2, .74), (38.6, .85), (46.6, .85), (50, .6), (n, .55)); boop = E((7.4, 0), (8.5, 1), (9.6, .9), (11.4, .1), (12.4, 0)); shut_ = E((14, 0), (15.4, 1), (33.6, 1), (35.4, 0)); smack = E((46.8, 0), (48.4, 1), (50.4, 1), (52.2, 0)); peep = E((24.4, 0), (25.6, 1), (27.6, 1), (28.8, 0)); blank = E((34.5, 0), (36.4, 1), (46.8, 1), (48.4, 0))
    o = K((0, 1.02), (4.4, 1.15), (13.6, 1.13), (36, 1.15), (46.8, 1.13), (52, 1.02), (n, 1.02))*(1-shut_)*blinks(f, 43)*(1-.86*smack); splat_ = K((14.2, 0), (15.6, 1.25), (17.4, .85), (19, 1), (33, 1), (35.4, 0)); up = E((20.4, 0), (25, 1), (32, 1), (35, 0)); wob = math.exp(-max(0, f-38.4)/1.5)*math.sin(2*math.pi*max(0, f-38.4)/3.1)*(38.4 < f < 45); c = to_cam_px(where(f)); hx, hy = head[0], head[1]
    knead = [dict(at=(hx, hy-2.3), r=2.7, push=1.05*boop, drag=(0, 0), flat=.95*boop, cap=0), dict(at=(c[0], c[1]+.6), r=3.4, push=.85*splat_*(1-.45*up), drag=(-.25*up, .95*up)), dict(at=(hx+3.6, hy-2.2), r=2.4, push=0, drag=(0, .42*wob))]
    p = close(head=head, face=face, drop=-.42*head[1]+.2*splat_, push=.35*head[2]-.3*up, sway=.45*head[0], tilt=-1.8*head[0], jaw=(K((0, 0), (4.3, 0), (5.3, 5), (7, 1.5), (11.2, 1), (13, 24), (15.6, 23), (20, 21), (32, 22), (34.4, 16), (36, 0), (46.8, 0), (48, 12), (50.2, 9), (51.6, 1), (53, 3.5), (n, 3.5)), 0, 0), open=(max(o, .72*peep), o), bliss=max(shut_*(1-.0*peep), .95*smack), happy=SMILE*(1-blank)+.62*max(shut_, smack), sniff=0, arch=1.+.45*float(key(f, (36, 0), (38, 1), (52, 1), (54, 0))), boop=boop, cross=11*boop, knead=knead,
              gaze=(0, -4*E((2, 0), (5, 1), (7, 1), (8.4, 0))), pawL=(0, 0, 1+.25*splat_*(1-up), 0), pawR=(0, 0, 1+.25*splat_*(1-up), 0), **EARS(ears))
    H, h_ = matrices(p)['head']; knead[0]['cap'] = min(GLASS, to_cam(H@np.array([0, 18.85, 8.75])+h_)[2])-.45
    if 4.4 < f < 6.8: t = blep(p, 1.05*step(f, 4.4, 6.9, 1)**.5)
    elif 11.9 < f < 35.8: t = splat(p, f)
    elif 47 < f < 51.8: t = swipe(p, (f-47)/4.8)
    elif f > 52.2: t = blep(p, K((52.2, .05), (53.6, 1.12), (55, 1), (n, 1)))
    else: t = None
    p['tongue'] = t; return p
def to_cam_px(q, z=GLASS): return on_glass(*q, z)
RING = 128
def shapes(a):
    """Outlines of the pressed tongue about its middle, a from the top clockwise: slab, peeling, crescent."""
    c, s = np.cos(a), np.sin(a); q = lambda v: np.sign(v)*np.abs(v)**.86; disc = np.stack([q(s), q(c)*(1+.05*np.sin(3*a+.6))], -1); tip = np.stack([np.sign(s)*np.abs(s)**.95*(1-.15*smooth(-c, -.2, 1)), 1.07*np.sign(c)*np.abs(c)**.97*(1+.03*np.sin(3*a+.6))-.05*np.exp(-(s/.30)**2)*(c > 0)], -1); return disc, tip, np.stack([s, np.where(c > 0, c, -.52*c)-.35], -1)
NP, NB = 70, 37   # rings of the pressed patch, and of the free tongue behind it
def splat(p, f):
    """Her tongue slapped on the glass. Where it presses it is as flat as the glass, pale and matt, with its roughness dragged into streaks; towards her mouth it lifts off, thick, dark and wet. It peels off like something wet and heavy: the edge nearer her mouth first, the other a picture later, the round tip last."""
    c = to_cam_px(where(f)); R = 2.86; K = lambda *k: flow_key(f, *k); w = K((11.9, .26), (13, .52), (14, .62), (15, .92), (16, 1.12), (17.4, .94), (19, .98), (24, .90), (30, .90), (33, 1.0), (34, .84), (35, .60), (36.2, .10)); h = K((11.9, .22), (13, .60), (14, .74), (15, .92), (16, 1.06), (17.4, .96), (19, 1.0), (24, 1.16), (30, 1.10), (33, 1.0), (34, .84), (35, .56), (36.2, .10)); off = K((11.9, 4.2), (13, 1.5), (14, .05), (14.6, 0), (34.9, 0), (36.2, 3.6)); pr = float(key(f, (ON-.2, 0), (15.2, 1), (34.2, 1), (35.6, .25), (36.2, 0)))
    a = np.linspace(0, 2*math.pi, RING, endpoint=False); disc, tip, moon = shapes(a); kh = float(key(f, (32.2, 0), (33.4, 1), (34.4, 1), (35.2, 0))); km = float(key(f, (34.3, 0), (35.2, 1))); peel = max(kh, km); O = disc*(1-peel)+tip*kh+moon*km; O = O/max(1., kh+km); near_, far_ = (float(key(f, *k)) for k in (((32.2, 0), (33, .8), (34, 1), (34.4, 1), (35.1, 0)), ((33.1, 0), (34, .8), (34.4, .8), (35.1, 0)))); crease = 1-.72*kh; ph = f*.42
    turn = math.radians(float(key(f, (19.5, 0), (28, 20), (33, 12), (36, 0)))); T = np.array([[math.cos(turn), math.sin(turn)], [-math.sin(turn), math.cos(turn)]]); jr, jt = matrices(p)['jaw']; lip = to_cam(jr@np.array([0, 17.25, 7.3])+jt); side, up = ((jr@np.array(v, float))@LENS for v in ((1., 0, 0), (0, 1., 0)))
    to_lip = (lip+up*1.15)[:2]-c[:2]; reach_ = np.linalg.norm(to_lip); aim_ = to_lip/max(reach_, R*.9); uneven = 1+(1-peel)*pr*(.034*np.sin(2*a+ph)+.026*np.sin(3*a-1.3*ph+1)+.013*np.sin(5*a+1.9*ph)); O = O*uneven[:, None]
    def lay(L): q = (L*[w*R, h*R])@T; return q*(1-(1-peel)*.27*np.clip(q@aim_/R, -.7, 1.2))[:, None]   # broad where it presses, narrower towards her mouth
    mirror = O[(RING//2-np.arange(RING)) % RING]; M = (O+mirror)/2; V, col, wet = [], [], []; z0 = GLASS-.015-off; free = np.array([.46, .060, .078]); pale = np.array([.84, .43, .43]); deep = np.array([.60, .105, .13]); lit = np.array([.98, .74, .74]); neck = lambda P: smooth((P@(to_lip/max(reach_, 1e-6)))/np.maximum(np.linalg.norm(P, axis=1), 1e-3), .35, .92)*smooth(reach_/R, .30, .85)
    for q in np.linspace(0, 1, NP)**.85:
        L = M+(O-M)*q; P = lay(L); x, y = L.T; nk = neck(P)*smooth(q, .25, .78); mid = .055*np.sin(y*2.6+ph*.6)+.02*np.sin(y*7); g = np.exp(-((x-mid)/(.075+.03*np.sin(y*4+1)))**2)*smooth(np.abs(y+.08), .80, .30)*(.75+.25*np.sin(y*9+ph)); fold = np.exp(-(x/.20)**2)*peel*crease; bottom = peel*smooth(y, .25, -.55); lx = x+.10*np.sin(y*3.1+1); up_ = np.clip(near_*smooth(lx-.42*y, .75-.62*near_, 1.02)+far_*smooth(-lx-.45*y, .80-.42*far_, 1.05), 0, 1); P = P-(np.c_[x*w, .25*y*h]*R*.26*up_[:, None]**1.5)@T   # an edge that has let go of the glass, curling back
        streak = np.sin(x*41+2.2*np.sin(y*3.1+x*5))*.5+np.sin(x*67-1.7*np.sin(y*4.3)+2)*.32+np.sin(x*23+y*9+3*np.sin(x*11))*.35+.30*np.sin(y*37+4*np.sin(x*19)); rr = q+.05*np.sin(4*a+ph)+.03*np.sin(7*a-ph); bloom = smooth(rr, .98, .12)*pr*(1-.75*nk)*(1-.85*bottom)*(1-.5*fold)*(1-.92*up_); seam = np.exp(-((up_-.10)/.07)**2)*pr*(near_+far_ > 0)*smooth(q, .3, .6)*(1-bottom)
        edge = max(0, (q-.90)/.10)**2; V.append(np.c_[P+c[:2], np.full(RING, z0)-.24*edge-.05*g*pr-.16*g*(1-pr)-.35*(1-pr)+(1-pr)*.55*(1-q*q)-.42*fold*(.35+.65*q)-.75*bottom*(1-.2*q)-.85*nk*q*pr-1.15*up_**1.3])
        C_ = deep*(1-bloom[:, None])+pale*bloom[:, None]; C_ = C_*(1+.085*streak*(1-.6*edge))[:, None]*(1-.34*g*pr-.40*g*(1-pr))[:, None]*(1-.62*fold)[:, None]; line = math.exp(-((q-.965)/.016)**2)*pr*(1-nk)*(1-.7*peel)*(1-up_); C_ = C_*(1-line*.85)[:, None]+lit*(.85*line)[:, None]; C_ = C_*(1-.45*(q > .985)*(1-nk))[:, None]; C_ = C_*(1-(nk*.88)[:, None])+free*(nk*.88)[:, None]; C_ = C_*(1-.30*up_)[:, None]; C_ = C_*(1-.22*seam)[:, None]+lit*(.22*seam)[:, None]; col.append(C_); wet.append(np.clip(1-pr*(1-.9*line)*(1-.85*nk*q)*(1-.8*bottom)*(1-.9*up_), 0, 1))
    rim = V[-1]; rm = rim.mean(0); open_ = min(1.15, p['jaw'][0]/20.); lip = lip+up*1.05*open_; mouth = lip+(np.sin(a)[:, None]*1.34)*side+(np.cos(a)[:, None]*(.42+.36*open_))*up; r0 = rim-rm; oval = np.sin(a)[:, None]*np.ptp(r0[:, 0])*.44*np.array([1., 0, 0])+np.cos(a)[:, None]*np.ptp(r0[:, 1])*.44*np.array([0, 1., 0])
    for q in np.linspace(0, 1, NB+1)[1:]:   # the free tongue, back to her lower lip: it leaves the glass in a curve, waisted, rounded
        s_ = float(smooth(q, 0, 1)); e_ = min(1., 3.0*q)*(.35+.65*peel); ring = (r0*(1-e_)+oval*e_)*(1-s_)*(1-(.22+.12*peel)*math.sin(math.pi*q))+(mouth-lip)*s_; ring[:, 2] -= .55*min(1., q*7)*(1-s_); m_ = rm*(1-s_)+lip*s_; m_[2] = rm[2]+(lip[2]-rm[2])*s_**1.35; V.append(m_+ring)
        shade_ = (.62+.38*min(1., q/.22))*(1-.42*q)*(1-.35*peel*math.exp(-q/.12)); C_ = np.tile(free*1.12*shade_, (RING, 1))*(1+.10*np.sin(a*9+q*14)*np.sin(q*21))[:, None]*(1-.40*np.exp(-(np.sin(a)/.16)**2)*(np.cos(a) > 0))[:, None]; col.append(C_); wet.append(np.ones(RING))
    for y, z in ((17.3, 6.6), (17.2, 5.9), (17.1, 5.2), (17.05, 4.5), (17.0, 3.8), (16.95, 3.2), (16.95, 3.0), (16.95, 2.9), (16.95, 2.8), (16.95, 2.7), (16.95, 2.6), (16.95, 2.55), (16.95, 2.5)): V.append(to_cam(jr@np.array([0, y, z])+jt)+up*1.05*open_*(z-2)/6+(mouth-lip)*.95); col.append(np.tile(free*.45, (RING, 1))); wet.append(np.ones(RING))
    return dict(verts=from_cam(np.concatenate(V)), col=np.c_[np.clip(np.concatenate(col), 0, .98), np.concatenate(wet)], press=pr)
def swipe(p, t):
    """A quick wipe over her own nose, from one corner of her mouth to the other."""
    t = min(1, max(0, t)); a = math.radians(float(key(t, (0, -78), (.9, 74)))); out = math.sin(math.pi*min(1, max(0, t)))**.55; m = matrices(p); (hr, ht), (jr, jt) = m['head'], m['jaw']; bed = np.array([[0, 17.0, 3.4], [0, 17.25, 5.0], [0, 17.4, 6.6]])@jr.T+jt
    tip = np.array([1.75*math.sin(a), 17.5+2.75*math.cos(a)*out, 8.7+.55*math.cos(a)]); mid = np.array([.95*math.sin(a), 17.35+.75*math.cos(a)*out, 9.35]); start = np.array([0, 17.1, 7.8]); C = np.array([start*(1-out)+q*out for q in (np.array([.2*math.sin(a), 17.05, 8.4]), mid, (mid+tip)/2+[0, .1, .22], tip)])@hr.T+ht; Q = np.concatenate([bed, C]); s = np.linspace(0, 1, len(Q)); u = np.linspace(0, 1, 50); L = np.stack([np.interp(u, s, Q[:, i]) for i in range(3)], -1)
    for _ in range(14): L[1:-1] = (L[:-2]+2*L[1:-1]+L[2:])/4
    k = np.r_[0, np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]; to_tip = k[-1]-k; T = np.gradient(L, axis=0); wide = np.tile(hr@np.array([math.cos(a*.75), -math.sin(a*.75), 0]), (50, 1)); return dict(line=L, wide=wide, half=1.18*np.sqrt(np.maximum(0, 1-np.clip(1-to_tip/1.2, 0, 1)**2.3)), thick=np.full(50, .30)*np.sqrt(np.maximum(.03, 1-np.clip(1-to_tip/.5, 0, 1)**2)), cup=np.full(50, .10), press=0)
def blep(p, k):
    """The tip of her tongue over her lower lip. k: how far it is out."""
    jr, jt = matrices(p)['jaw']; o = min(0, k-.55); L = np.array([[0, 17.02, 3.8+o], [0, 17.05, 5.2+o], [0, 17.0, 6.5+o], [0, 16.9, 7.1+.6*k], [0, 16.75-.5*k, 7.1+1.0*k], [0, 16.7-1.25*k, 7.1+1.0*k]])@jr.T+jt; s = np.linspace(0, 1, 6); u = np.linspace(0, 1, 40); L = np.stack([np.interp(u, s, L[:, i]) for i in range(3)], -1)
    for _ in range(4): L[1:-1] = (L[:-2]+L[1:-1]*2+L[2:])/4
    d = np.clip((1-u)/.26, 0, 1); return dict(line=L, wide=np.tile(jr@[1., 0, 0], (40, 1)), half=.92*np.sqrt(1-(1-d)**2.4), thick=np.full(40, .26)*np.sqrt(np.maximum(.03, 1-(1-d)**4)), cup=np.full(40, .10), press=0)
LOOK = 20
def look(f):
    """Pleased with herself: the tip of her tongue forgotten outside, a small pant, a slow happy blink, ears quivering."""
    f = f % LOOK; b = .5-.5*math.cos(2*math.pi*f/10); s = math.sin(2*math.pi*f/LOOK); q = math.exp(-((f-5)/1.1)**2)*math.sin(f*2.6)+.7*math.exp(-((f-16)/1.0)**2)*math.sin(f*2.6); c = 1-blinks(f, 11.5)
    p = close(head=(.10*s, .14*b, .12*b), face=(-1.2*b, 1.2*s, 2.2*s), push=.12*b, jaw=(3.5+2.6*b, 0, 0), open=1.02*(1-c), bliss=min(1., 1.5*c), happy=SMILE+.4*c, **{k: tuple(np.array(v)+np.array([0, 0, (5 if k[-1] == 'L' else -4)*q])) for k, v in EARS(.55+.05*b).items()}); return dict(p, tongue=blep(p, 1+.10*b))
BACK = 38; LET_GO = 4.5
def back(f):
    """Pushes off, drops on her front paws, whirls round with her eyes on you till the last moment, trots off with her tail going, finds you again first and sits where she was."""
    n = BACK-1
    if f >= n: return {}
    if f <= LET_GO:
        u = flow_key(f, (0, 0), (2.4, 1), (LET_GO, -1.6)); k = float(key(f, (0, 0), (LET_GO, 1))); o = 1-float(key(f, (0, 0), (3, 1))); pr = 1+.6*step(f, 0, LET_GO+.2, 1); p = close(head=(0, -.7*max(0, u)+.5*k, .5*u), face=(3*u, 0, -3*k), push=.8*u, drop=.7*u, pawL=(0, 0, pr*(1-.75*k), 0), pawR=(0, 0, pr*(1-.75*k), 0), open=1.02, happy=SMILE, jaw=(3.5*o, 0, 0), **EARS(.55-.5*k)); return dict(p, tongue=blep(p, o) if o > .02 else None)
    sh0, hd0 = from_cam((0, -8.3+1.12, 37.6-1.28)), from_cam(np.array([0, .7, 35.6])+[0, .5, -.8]); w = float(key(f, (LET_GO, 0), (9.6, 1))); x = flow_key(f, (LET_GO, 0), (8.4, -1.9), (15, -1.3), (25, 0), (n, 0)); z = flow_key(f, (LET_GO, sh0[2]-2.6), (9, 28.), (13.5, 20.5), (23.5, 2.2), (27, -.4), (30.5, 0), (n, 0)); q = max(0, flow_key(f, (LET_GO, 0), (9, .95), (23.5, 1), (30, -.03), (n, 0)))
    yaw = flow_key(f, (LET_GO, 0), (6.6, 14), (9, 62), (13, 160), (16, 186), (18.5, 208), (23.2, 312), (26.8, 366), (29.4, 359), (32, 360)); looks = flow_key(f, (LET_GO, 0), (7.4, 4), (9, 26), (12.4, 162), (15.4, 192), (17.6, 224), (21, 330), (23.4, 362), (26, 358), (29, 360)); tr = float(key(f, (9.4, 0), (11.6, 1), (21.5, 1), (25, 0))); P, F, bob, sway = gait(f-9.4, 5.6, high=2.4); dip = step(f, 6.6, 10.6, 1)
    y = flow_key(f, (LET_GO, sh0[1]-9), (6.4, 2.8), (8.3, -1.3), (10.6, .4), (12.4, 0), (23, 0), (28.6, .25), (30.6, -.8), (33.4, .16), (n, 0))+tr*1.1*bob+step(f, 22.4, 26.6, 1.6); sit = float(key(f, (25.6, 0), (30, 1))); pw, ft = {}, {}
    for i, m in ((1, 'L'), (-1, 'R')):
        g0 = paw_glass(m, *PAWS[m], .4); rest = np.array([i*2.6, 1.9, 4.0]); quad = np.array(P[m]['at'], float); quad[2] = 5.9+(quad[2]-5.9)*tr; lf = P[m]['lift']*tr; W = np.array([x, 0, z])+Ry(yaw)@lerp(quad, rest, sit)+[0, lf*(1-sit), 0]; u = float(key(f, (LET_GO, 0), (8.2, 1)))
        pw[m] = dict(world=lerp(g0['world'], W, u)+np.array([0, 0, -2.2])*4*u*(1-u), turn=mix({'a': g0['turn']}, {'a': Ry(yaw)@euler((P[m]['turn'][0]*tr*(1-sit), 0, 0))}, u)['a'], arm=tuple(np.array(g0['arm'])*(1-u)))
        rf = np.array([i*5.3, 1.3, .8]); qf = np.array(F[m]['at'], float); qf[2] = -4.4+(qf[2]+4.4)*tr; up_ = float(key(f, (LET_GO, 1), (9, 0))); ft[m] = dict(at=lerp(qf, rf, sit)-np.array([0, 4.5*up_, 0]), lift=F[m]['lift']*tr*(1-sit), turn=(F[m]['turn'][0]*tr*(1-sit)+30*up_, 0, 0))
    hd = lerp(hd0-sh0-(HEAD-SH), (0, 0, 0), w); t = float(key(f, (LET_GO, 1), (25.5, 1), (33, 0))); wg = float(key(f, (6, 0), (11.6, 1), (25.5, 1), (34, 0)))
    return dog(q, (x, z), y, yaw, pitch=9*dip, roll=3*sway*tr, twist=3*sway*tr, head=(hd[0], hd[1]+.5*bob*tr-.45*dip, hd[2]+.7*tr), face=(-10.8*(1-w)+5*dip+3*tr*bob+3*step(f, 29, 34, 1), looks-yaw, -5*sway*tr-3*(1-w)), paws=pw, feet=ft, tail=t, mid=1-sit, high=1-.72*float(key(f, (LET_GO, 0), (10, 1), (22, 1), (27, 0))), wag=(.50*wg*wave(f, 5.6), .6*wg*wave(f, 5.6, .1)-.1*(1-w), .7*wg*wave(f, 5.6, .2)+.07*(1-w)), light=(0, 0, min(36., z+.4*max(0, z-20)) if z > 0 else 0), open=blinks(f, 32)*(1+.02*float(key(f, (25, 1), (34, 0)))), arch=1., ruff=float(key(f, (6.5, 0), (9, 1), (19, 1), (26, 0))), happy=float(key(f, (LET_GO, .4), (26, .6), (n, 0))), jaw=(9*tr, 0, 0), **EARS(flow_key(f, (LET_GO, .05), (11, .25), (27, .5), (n, 0))), **({'glass': GLASS} if f < 9 else {}))

# ---------- over the edge of the screen ----------
def FLAT(k=1.): p = {b: rig.MOODS['worried'][b] for b in ('earL', 'earR', 'tipL', 'tipR')}; return {b: tuple(np.array(v, float)*k) for b, v in p.items()}
def quiver(e, a): return {b: tuple(np.array(v, float)+np.array([0, 0, a if b[-1] == 'L' else -a])) for b, v in e.items()}
def skid(f):
    """Leaning right back against the slide, rump down, front legs braced; each time a paw slips the jolt goes through all of her."""
    w = 2*math.pi*f/8; slip = lambda a: (lambda t: float(key(t, (0, 0), (.9, 1), (3.6, 0))) if t < 3.6 else 0.)((f-a) % 8); l, r_ = slip(0), slip(4); j = l+r_; tilt = r_-l; P = {}
    for i, n, k in ((1, 'L', l), (-1, 'R', r_)): P[n] = dict(at=(i*(3.5+.7*k), 1.9, 8.6+2.3*k), lift=1.0*k, turn=(-16+10*k, i*14, 0))
    F = {n: dict(at=(i*6.4, 1.35, 4.6+.5*j), turn=(-18, i*16, 0)) for i, n in ((1, 'L'), (-1, 'R'))}
    return dog(0, (.5*tilt, -5.4), -2.6-.75*j, pitch=-19-4*j, roll=5*tilt, bend=(-5, 0, 2*tilt), head=(.7*tilt, -2.3-.35*j, 2.6), face=(13+3*j, 9-3*tilt, 3-7*tilt), paws=P, feet=F, tail=.0, open=1.12, arch=1., gaze=(-22, 11), jaw=(4, 0, 0), fly=0, **quiver(FLAT(1.), 4*math.sin(2*w+.8)))
EDGE = 474
def hold(i, dx=0., dy=0., slack=0., grip=0.):
    """A front paw lying on the edge of the screen, wide and low, knuckles up, toes over it to you; her arm is hidden behind it. dx, dy: pixels, down is off the edge."""
    c = on_glass(240+i*112+dx, EDGE-36+dy, 12.); return dict(world=from_cam(c), turn=(16+10*grip+12*slack, i*10, -i*5), arm=None)
MITT = {'L': (.30, -.26, .10), 'R': (.30, -.26, .10)}
def hung(head=(0, 0, 0), face=(0, 0, 0), body=(0, 0, 0), roll=0., paws=None, feet=None, **e):
    """All her weight on two paws, her chin on the edge. head and body: moved from there, in units."""
    hd = from_cam((0, -12.15, 8.0))+np.array(head, float); sh = from_cam((0, -12.15, 8.0))-(HEAD-SH)+[0, .2, -1.2]+np.array(body, float); feet = feet or {n: dict(at=(i*4, -1, -1), turn=(40, 0, 0)) for i, n in ((1, 'L'), (-1, 'R'))}; P = {n: behind(n, i, w, sh) for (i, n), w in zip(((1, 'L'), (-1, 'R')), (paws or {'L': hold(1), 'R': hold(-1)}).values())}
    p = dog(0, (sh[0], sh[2]-2.6), sh[1]-9.0, roll=roll, tail=1, paws=P, feet=feet, fly=1, light=(0, 0, 8.), splay=MITT, arch=1., **e); aim = aim_tail({'root': p['root']}, *DOWN_TAIL); aim.pop('root'); p.update(aim); return head_at(p, hd, LENS@euler(face))
def behind(n, i, w, sh, k=1.):
    """Her arm comes to the paw from behind and below, so only the paw shows over the edge."""
    s0 = np.array(w['world'])+[-i*1.2, -4.6, -5.2]; return dict(w, arm=tuple((s0-(sh+[i*2.7, 0, 0]))*k))
DOWN_TAIL = ((.3, -1, -.1), (.1, -1, 0), (-.1, -1, .2))
PEEK = 20
def peek(f):
    """Hanging on outside the screen: a worried look along the edge, she sinks, a paw slips off, she hauls herself back up in a hurry and looks at you."""
    f = f % PEEK; sink = flow_key(f, (0, 0), (2, .06), (7.4, .80), (8.6, 1.12), (10.6, -.16), (12.2, .06), (14, 0), (20, 0)); sl = float(key(f, (6.6, 0), (8.2, 1), (9.2, .9), (10.8, 0))); up = float(key(f, (10.8, 0), (12.6, 1), (17, 1), (19.6, 0))); pull = float(key(f, (8.2, 0), (9.6, 1), (11.6, 0)))
    P = {'L': hold(1, 0, 3*sink, .3*sink, .6*max(0, sink)), 'R': hold(-1, 5*sl, 4*sink*(1-sl)+34*sl-9*step(f, 9.2, 11.4, 1), .4*sl)}
    return hung(head=(.35*sl, -1.35*sink+.12*up, 0), face=(-7+3*sink-3*up, 12*(1-up), 3-3*up-9*sl), body=(.5*sl, -1.1*sink, 0), roll=5*sl, paws=P, open=1.07*blinks(f, 11.4)*(1-.35*pull), gaze=tuple(lerp((-25, 4), (0, 10), up)), jaw=(3*pull, 0, 0), **quiver(FLAT(1-.12*up), 4*math.exp(-((f-8.4)/1.5)**2)*math.sin(f*2.4)))
CLIMB = 20
def climb(f):
    """Strains, gets an elbow over, a hind paw finds the edge, heaves herself up and sits. Backwards from the middle it is her slipping off."""
    n = CLIMB-1
    if f <= 0: return peek(0)
    if f >= n: return {}
    pin = 1-float(key(f, (12.6, 0), (16.6, 1))); over = flow_key(f, (12.6, 0), (15.6, -.12), (17.4, -.05), (n, 0)); f = f*23/n; n = 23; a = peek(0)
    up = flow_key(f, (0, 0), (2.4, -.06), (6.6, .44), (8.4, .36), (13.0, 1.02), (14.6, 1.10), (17.2, .945), (20, 1.01), (n, 1)); fw = flow_key(f, (0, 1), (9, .95), (13, .6), (17, .02), (n, 0)); e = float(key(f, (11, 0), (15, 1))); side = flow_key(f, (0, 0), (3, .4), (6.6, -1), (9.5, -.5), (12.4, .7), (16, -.1), (n, 0))
    hd0 = from_cam((0, -12.15, 8.0)); sh0 = hd0-(HEAD-SH)+[0, .2, -1.2]; sh = np.array([1.3*side, sh0[1]+(SH[1]-sh0[1])*up, SH[2]+(sh0[2]-SH[2])*fw]); hl = flow_key(f, (0, 0), (2.4, -.06), (5.8, .47), (8.4, .38), (12.4, 1.03), (14.4, 1.08), (17.6, .955), (20.4, 1.01), (n, 1)); hd = np.array([1.7*side, hd0[1]+(HEAD[1]-hd0[1])*hl, HEAD[2]+(hd0[2]-HEAD[2])*fw])
    P, S = {}, {}; elbow = float(key(f, (3.4, 0), (6.2, 1), (11.5, 1), (14.5, 0))); hid = 1-float(key(f, (2.4, 0), (7, 1)))
    for i, m, t0 in ((1, 'L', 13.6), (-1, 'R', 15.4)):
        h = hold(i); u = float(key(f, (t0, 0), (t0+3.2, 1))); k = elbow if m == 'L' else .55*float(key(f, (7.6, 0), (10, 1), (12, 1), (15.4, 0))); rest = np.array(BONES['paw'+m][1], float); w = lerp(h['world']+np.array([i*.6*k, .25*k, -.2*k]), rest, u)+[0, 1.5*4*u*(1-u), 0]; T = np.array(h['turn'], float); d = dict(world=w, turn=tuple(lerp(T+[0, i*34*k, 0], (0, 0, 0), u))); b = behind(m, i, d, sh)['arm']; P[m] = dict(d, arm=tuple(np.array(b)*hid+np.array([0, 1.6, .5])*(1-hid)*(1-u))); S[m] = tuple(np.array(MITT[m])*(1-u))
    here = np.array([sh[0], 0, sh[2]-2.6]); F = {}
    for i, m, t0 in ((1, 'L', 12.4), (-1, 'R', 8.0)):
        u = float(key(f, (t0, 0), (t0+2.6, 1))); s2 = float(key(f, (t0+2.4, 0), (t0+6.6, 1))); low = here+[i*4, sh[1]-9-1, -1]; ledge = np.array([i*7.0, 1.9, 6.4]); scr = .9*math.sin((f-t0)*2.6)*u*(1-s2); w = lerp(lerp(low, ledge, u), BONES['foot'+m][1], s2)+[0, .9*max(0, scr)+1.2*4*s2*(1-s2), .8*scr]; F[m] = dict(world=w, turn=tuple(lerp(lerp((40, 0, 0), (12, i*22, 0), u), (0, 0, 0), s2)), hip=-26*u*(1-s2))
    squeeze = max(float(key(f, (2.4, 0), (3.4, 1), (6.2, 1), (7.2, 0))), float(key(f, (8.6, 0), (9.6, 1), (11.6, 1), (12.6, 0)))); g = float(key(f, (1, 1), (4, 0))); eff = float(key(f, (2, 0), (5, 1), (12, 1), (14, 0)))
    p = dog(0, (sh[0], sh[2]-2.6), sh[1]-9.0, pitch=16*float(key(f, (5, 0), (10.5, 1), (15, 0))), roll=-7*side*(1-e*.4), paws=P, feet=F, tail=float(key(f, (9, .8), (14, .7), (n-1, 0))), wag=.25*wave(f, 5), fly=1 if f < 17 else 0, light=(0, 0, 8.*fw), splay=S, arch=1., **FLAT(max(0, pin)+over)); p.update({k: p.get(k, (0, 0, 0)) for k in ('tail0', 'tail1', 'tail2')})
    if f < 13: p.update(mix({k: a[k] for k in ('tail0', 'tail1', 'tail2')}, {k: p[k] for k in ('tail0', 'tail1', 'tail2')}, float(key(f, (6, 0), (13, 1)))))
    face = lerp((-7, 12, 3), (0, 0, 0), float(key(f, (0, 0), (4, 1)))); head_at(p, hd, mix({'a': LENS@euler(face)}, {'a': euler((0, 0, 0))}, float(key(f, (4, 0), (17, 1))))['a']@euler((-8*eff+5*step(f, 14.5, 19.5, 1), 0, -9*side)))
    p.update(open=(1+.07*(1-e))*(1-squeeze)*blinks(f, 18.4), bliss=.40*squeeze, gaze=tuple(lerp((0, 6*eff), (-25, 4), g)), happy=.35*step(f, 15, 23, 1), jaw=(5*squeeze, 0, 0)); return p
PINNED = {b+n: (x, i*y, i*z) for i, n in ((1, 'L'), (-1, 'R')) for b, (x, y, z) in (('ear', (-38, 8, -48)), ('tip', (-15, 0, -20)))}   # flat down the sides of her head, clear of her arms
DANGLE = 20; GRIP = 48; APART = 45; HUNG = -18.   # the row of the picture where the rim is, how far each paw is from the middle, and how far back she hangs
def hook(i, bend=-14., curl=94., slide=0., up=0., load=1., dx=0., flat=1., top=1.75):
    """A front paw hooked over the rim towards you: its sole on the rim, knuckles above, toes and claws hanging in front. slide: 0 the heel of the paw on the rim, 1 only the toes; up: pixels clear of it."""
    import dress
    n = 'L' if i > 0 else 'R'; wide = (.26+.10*load, (-.46-.06*load)*flat, .16+.20*flat); w = np.zeros((1, len(rig.NAMES))); w[0, rig.IX['paw'+n]] = 1; q = dress.splay(np.array([[i*2.6, .1, 4.1+2.1*slide]]), w, dict(splay={n: wide}, curl={n: curl}))[0]
    T = LENS@euler((bend, i*6, i*3)); at = from_cam(on_glass(240+i*APART+dx, GRIP-up, HUNG+3.4))-T@(q-np.array(BONES['paw'+n][1])); return dict(world=at, turn=T, splay=wide, curl=curl, ledge=(at+T@(q-np.array(BONES['paw'+n][1])), LENS@np.array([0, 1., 0]), top))
def dangle(f):
    """Clinging to the rim of the green screen above her, belly to you: both front paws hooked over it, arms at full stretch, head sunk between them, hips and tail swinging late. She pedals for a hold; her left paw slips, she drops a little, flings it up and grabs again."""
    f = f % DANGLE; w = 2*math.pi*f/DANGLE; K = lambda *k: flow_key(f, *k); sw, late, last = (math.sin(w-2*math.pi*t/DANGLE) for t in (0, 3.2, 5.6)); px = (D-HUNG)/826.7
    slip = K((0, 0), (5, 0), (7.4, .55), (9, 1), (10.4, .5), (12, 0), (20, 0)); fling = K((0, 0), (8.8, 0), (10.4, 1), (12, 0), (20, 0)); slap = K((0, 0), (11.6, 0), (12.6, 1), (15, .1), (17, 0), (20, 0)); sag = K((0, 0), (5.4, 0), (9.2, 1), (12, .55), (14, -.22), (16.6, .06), (20, 0)); strain = K((0, 0), (12.4, 0), (14, 1), (17, .2), (20, 0))
    G = {'L': hook(1, -14+4*slip+12*fling, 94-16*slip-6*fling, .85*slip-.5*fling, 11*fling, .6+.9*slap, 2*slip+2*fling, 1-.35*max(fling, .5*slip), 1.75+.3*slip+.5*fling), 'R': hook(-1, -14+3*sag, 94+4*sag, 0, 0, 1+.7*sag)}
    hd = from_cam(on_glass(240+4*sw+3.5*sag, 156+6*sag-2.5*strain, HUNG+1.6)); sh = from_cam(on_glass(240+4.5*sw+4*sag, 257+7*sag-2*strain, HUNG)); F = {}
    p = dog(0, (sh[0], sh[2]-2.6), sh[1]-9.0, fly=1, splay={n: g['splay'] for n, g in G.items()}, curl={n: g['curl'] for n, g in G.items()}, round=('pawL', 'pawR'), open=1.08*blinks(f, 16.4)+.05*sag, arch=1., gaze=(-5+4*sw+15*sag, 3+7*sag), jaw=(1+1.2*max(0, sag), 0, 0), light=tuple(from_cam((0, 0, HUNG))-[0, TY, 0]), claws=1.7, bare_haunch=True, **quiver(PINNED, 5*math.sin(2*w+.5)*(1-.5*sag)+9*slap))
    p['spine_t'] = (0, 1.7+.25*sag, 0); p['root'] = Rz(8.5*late+5*sag)@Ry(5*late)@Rx(-11); p['spine'] = Rz(-4.5*late-2*sag)@Rx(7); p['chest'] = Rz(-2*sw); R, t = matrices(p)['chest']; p['pos'] = tuple(np.array(p.get('pos', (0, 0, 0)))+sh-(R@SH+t)); A, b = matrices(p)['root']
    for i, n, ph in ((1, 'L', 0.), (-1, 'R', .5)):   # her hind feet run round and round, one after the other, and find nothing
        u = 2*math.pi*(2*f/DANGLE+ph); s_, c_ = math.sin(u), math.cos(u); H = Rz(3*late)@Rx(20-24*s_); p['hip'+n] = A.T@H; p.pop('foot'+n+'_t', None); p['foot'+n] = H.T@Rx(50+24*c_); goal = A@np.array(BONES['hip'+n][1])+b+np.array([i*.5+.9*late, -5.7+1.5*s_, 2.0+2.4*c_]); R, t = matrices(p)['hip'+n]; p['foot'+n+'_t'] = tuple(R.T@(goal-(R@np.array(BONES['foot'+n][1])+t)))
    C, c = matrices(p)['chest']; long = {}
    for i, n in ((1, 'L'), (-1, 'R')):   # shoulders up beside her ears, arms straight and pulled long
        g = G[n]; S, E, W = (np.array(BONES[k+n][1]) for k in ('arm', 'elb', 'paw')); back = np.array([0, 1.25, .5]); g = dict(g, back=back, world=g['world']-back); to = from_cam(on_glass(240+i*50+4*sw+3*sag, 150+7*sag, HUNG-.6))-g['world']; l = np.linalg.norm(to); u = to/l; own = .985*(np.linalg.norm(S-E)+np.linalg.norm(W-E)); long[n] = (g['world'], u, l/own); p['arm'+n+'_t'] = tuple(C.T@(g['world']+u*own-c)-S); reach(p, n, g['world'], g['turn']); E_ = matrices(p)['elb'+n][0]; p['paw'+n+'_t'] = tuple(np.array(p['paw'+n+'_t'])+E_.T@g['back'])
    p['long'] = long; p['ledge'] = {n: g['ledge'] for n, g in G.items()}; head_at(p, hd, LENS@euler((5-4*sag+2*strain, 5+4*sw+7*sag, 4*sw-8*sag))); aim = aim_tail({'root': p['root']}, (.75, -.55-.25*sag, .5+.15*late), (.45+.15*late, .45+.25*late-.3*sag, .8), (-.35+.35*last, .95, .25)); aim.pop('root'); p.update(aim); return p

# ---------- what the renderer and the app ask for ----------
PARTS = {'near': {'come': (COME, come), 'sniff': (18, sniff), 'lick': (LICK, lick), 'look': (LOOK, look), 'back': (BACK, back)}, 'hang': {'skid': (8, skid), 'climb': (CLIMB, climb), 'peek': (PEEK, peek), 'dangle': (DANGLE, dangle)}}
LOOPS = ('look', 'skid', 'peek', 'dangle')
_SP = {}
def posed(kind, part, f):
    N, fn = PARTS[kind][part]
    if part in LOOPS: return fn(f % N)
    f = min(max(f, 0), N-1); p = dict(fn(float(f)))
    if part not in _SP: n = (N-1)/1.5+1; _SP[part] = rig.springs(lambda t: fn(min(N-1., t*1.5)), int(math.ceil(n)), cap=1.4)
    if f <= 0 or f >= N-1: return p
    T, A = _SP[part]; A = A if part != 'lick' else {k: v*(1-.999*float(key(f, (36.4, 0), (38.6, 1), (47, 1), (50, .5)))) for k, v in A.items()}; tails = {k: p.get(k) for k in ('tail0', 'tail1', 'tail2')}; p = rig.sprung(p, T, A, f/1.5)
    if part != 'climb': p.update({k: v if v is not None else (0, 0, 0) for k, v in tails.items()})   # her tail is waved by hand
    return p
def shot(kind, part, n):
    """-> pose, the pose her fur remembers. Fur trails behind how she turns and bends, not behind how fast she crosses the room."""
    N = PARTS[kind][part][0]; p = posed(kind, part, n); late = 1.8*min(1, n/3, (N-1-n)/4) if part not in LOOPS else 0; late = late*(1-float(key(n, (36.5, 0), (39, 1), (46.8, 1), (49, 0)))) if part == 'lick' else late
    if late <= 0: return p, None
    l = posed(kind, part, n-late); d = np.array(p.get('pos', (0, 0, 0)), float)-np.array(l.get('pos', (0, 0, 0)), float); r = np.linalg.norm(d); l = dict(l, pos=tuple(np.array(l.get('pos', (0, 0, 0)), float)+d*(1-min(1, .9/max(r, 1e-6))))); return p, l
_PAD = None
def touch(part, f):
    """The 30 numbers of near_t for one close-up picture, measured on the shapes themselves."""
    import dress
    global _PAD
    if _PAD is None: v, _, w = dress.pad_mesh(); _PAD = v, w
    def seen(g):
        p, _ = shot('near', part, g); out = {'paws': [None, None], 'tongue': None}
        if p.get('glass'):
            v, w = _PAD; R, t = rig.blend(w, p); q, _ = press_pads(flatten(np.einsum('nij,nj->ni', R, v)+t, GLASS, p, w, clip=False), GLASS); c = to_cam(q); px = pixel(q)
            for i, n in ((0, 'R'), (1, 'L')):
                k = (w[:, rig.IX['paw'+n]] > .5) & (c[:, 2] > GLASS-.075); pr = min(1, max(0, p.get('press', {}).get(n, 0)))
                if k.sum() > 40 and pr > 0: a, b = px[k].min(0), px[k].max(0); out['paws'][i] = ((a+b)/2, float((b-a).mean()/2), pr)
            if p.get('tongue') is not None and part == 'lick':
                q = clamp(dress.tongue_mesh(p['tongue']), GLASS); k = to_cam(q)[:, 2] > GLASS-.12; pr = p['tongue']['press']
                if k.sum() > 60 and pr > .04: out['tongue'] = pixel(q[k]), pr
        R, t = matrices(p)['head']; tip = R@(dress.NOSE+[0, 0, .6])+t; out['nose'] = pixel(tip); out['pose'] = p; return out
    s = seen(f); o = [0]*30
    if s['tongue']:
        P, pr = s['tongue']; a, b = path_at(f-.5), path_at(f+.5); d = b-a; r = math.atan2(d[1], d[0]); u = np.array([math.cos(r), math.sin(r)]); w = np.array([-u[1], u[0]]); A, B = P@u, P@w; m = u*(A.min()+A.max())/2+w*(B.min()+B.max())/2; o[:6] = [m[0], m[1], (B.max()-B.min())/2, (A.max()-A.min())/2, r*1000, pr*1000]
    for i, x in enumerate(s['paws']):
        if x: o[6+4*i:10+4*i] = [*x[0], x[1], x[2]*1000]
    am = breath(part, f); nx, ny = s['nose']
    if am > 0: o[14:18] = [nx, ny+26, 58+34*am, am*1000] if part != 'lick' else [nx, ny+30, 40+26*am, am*1000]
    o[18:20] = [nx, ny]; return [int(round(float(v))) for v in o]
def path_at(f): return where(min(35.4, max(14.2, f)))
def breath(part, f):
    if part == 'sniff': return round(sum(.85*math.exp(-((f-a)/1.3)**2) for a in (6.2, 9.8, 14.0)), 2) if 3 < f < 17 else 0
    if part == 'lick': return round(max(0, 1-abs(f-9.6)/2.4), 2)   # out of her nostrils, while her nose is on the glass
    if part == 'look': return round(.45*(.5-.5*math.cos(2*math.pi*(f-2)/12)), 2)
    return 0
