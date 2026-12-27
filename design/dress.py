"""Everything of Lebu that a pose moves, in plain numpy: lids, eyes, nose, claws, pads and tongue.
lebu.py renders them in Blender; preview.py draws them in a moment without Blender."""
import math, os
import numpy as np
import rig
from model import MODELS, dog
from rig import smooth
HERE = os.path.dirname(os.path.abspath(__file__)); DENS = float(os.environ.get('DENS', 1)); SEG = 6
M = MODELS['real']; F_ = M['fur']; M = dict(M, blaze=F_['blaze']); EYE = np.array(M['eye'][:3]); ER = M['eye'][3]; NOSE = np.array(M['nose'][:3])
unit = lambda v: v/np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True))
FACE_R = None   # how far the face skin is from the eye's centre: measured by lebu.py, kept in .work/face_r.npy
# ---------- face parts: eyeballs, lids that sweep, nose ----------
PSC = 74.; PS = np.linspace(-90, 90, 41); LV = np.array([0, .02, .045, .075, .13, .22, .34, .5, .7, 1.])
def eye_frame():
    """Her left eye: outward, up, forward. Set back a little so it sits in the head instead of on it."""
    Z = unit(np.array([.26, -.03, 1])); X = unit(np.cross([0.10, 1, 0], Z)); Y = np.cross(Z, X); return EYE-Z*.22, X, Y, Z
EC, EXX, EYY, EZZ = eye_frame()
def margins(psi, o, happy, arch=0., bliss=0.):
    """Angles of the upper and lower lid edge along the eye, in degrees. Closed, they meet in a soft downward curve.
    arch lifts the inner end as the lids close, or they slope down to her nose and she looks cross; bliss pushes the lower lid up, so that they meet in a happy arch."""
    w = np.maximum(0, 1-(np.abs(psi)/PSC)**2.2)**.62; shut_ = -21+3*happy; tilt = -8*psi/PSC*o+(4*psi/PSC+5+3*happy)*(1-o)
    up = (56-10*happy-8*psi/PSC)*o+shut_*(1-o); lo = (-50+30*happy)*o+(shut_-1.0)*(1-o); s = min(1., 2.2*max(0., 1-o)); a = -13*arch*s*psi/PSC
    if bliss: tilt, up, lo = tilt*(1-bliss*(1-o))-13*bliss*(1-o), up+(17-shut_)*bliss*(1-o), lo+(16-lo)*bliss*(1-o)
    return tilt+a+(up-tilt)*w, tilt+a+(lo-tilt)*w-.4
RK = 4.5; TH = np.linspace(-112, 112, 57)
def face_r(psi, th):
    i = np.clip((np.asarray(psi)+90)/4.5, 0, len(PS)-1.001); j = np.clip((np.asarray(th)+112)/4, 0, len(TH)-1.001); a, b = i.astype(int), j.astype(int); u, v = i-a, j-b
    return FACE_R[a, b]*(1-u)*(1-v)+FACE_R[a+1, b]*u*(1-v)+FACE_R[a, b+1]*(1-u)*v+FACE_R[a+1, b+1]*u*v
def on_lid(psi, v, upper, o, happy, h=0., shape=(0, 0)):
    """Point on a lid; v 0 at the edge, 1 deep in the socket. h lifts it off the skin."""
    a, b = margins(psi, o, happy, *shape); th = a+v*(108-a) if upper else b-v*(106+b); t, p = np.radians(th), np.radians(psi); r = ER*(1.0+.055*smooth(v, 0, .05)); r = r+(np.logaddexp(RK*r, RK*face_r(psi, th))/RK-r)*smooth(v, .02, .34)+h
    return EC+(r*np.sin(p))[:, None]*EXX+(r*np.cos(p)*np.sin(t))[:, None]*EYY+(r*np.cos(p)*np.cos(t))[:, None]*EZZ
def lid_mesh(o, happy, shape=(0, 0)):
    V = [on_lid(PS, np.full(len(PS), v), up, o, happy, shape=shape) for up in (True, False) for v in LV]; return np.concatenate(V)
def grid(nu, nv, off=0, flip=False):
    i = np.arange((nv-1)*nu).reshape(nv-1, nu)[:, :-1].ravel()+off; q = np.stack([i, i+1, i+nu+1, i+nu], -1); return q[:, ::-1] if flip else q
nP = len(PS); nV = len(LV); LID_F = np.concatenate([grid(nP, nV), grid(nP, nV, nP*nV, True)])
r_ = np.random.default_rng(11); nl = int(9500*DENS); LS = dict(psi=r_.uniform(-86, 86, nl), v=r_.random(nl)**.85, up=r_.random(nl) < .62, l=r_.uniform(.7, 1.15, nl), jit=r_.normal(0, .10, (nl, 3))); LS['v'] = np.maximum(LS['v'], .05*(1-smooth(np.abs(LS['psi']), PSC-6, PSC+2)))+.0; nh = 26; LH = dict(psi=np.linspace(-34, 60, nh)+r_.normal(0, 1.2, nh), l=r_.uniform(.42, .72, nh), jit=r_.normal(0, .07, (nh, 3)))
_g = np.stack([LS['psi']*.0262, LS['v']*2.4+4*LS['up']], -1); _l = r_.choice(nl, nl//11, replace=False); LEAD = np.empty(nl, int)
for _i in range(0, nl, 500): LEAD[_i:_i+500] = _l[((_g[_i:_i+500, None]-_g[_l][None])**2).sum(2).argmin(1)]
LK = r_.uniform(.35, .8, (nl, 1, 1))
def lid_fur(o, happy, shape=(0, 0)):
    """Short coat on both lids, moving with them, and a few lashes. Her left eye."""
    P = np.empty((nl+nh, SEG, 3)); s = np.linspace(0, 1, SEG)
    for up in (True, False):
        k = LS['up'] == up; psi, v = LS['psi'][k], LS['v'][k]; a = on_lid(psi, v, up, o, happy, shape=shape); n = unit(a-EC); away = unit(on_lid(psi, v+.04, up, o, happy, shape=shape)-a); q = np.sin(np.radians(psi))[:, None]; d = unit(away*(.75-.5*o)*(1-q**6)+(EXX*(1-.5*q**2)-EZZ*1.1*np.maximum(q, 0)**2)*(.6+.3*o)+EYY*(1.1 if up else -1.1)*np.minimum(q, 0)**2+LS['jit'][k]); d = unit(d-(d*n).sum(1, keepdims=True)*n); L = (.32+1.9*np.minimum(v, .55))*LS['l'][k]
        P[:nl][k] = a[:, None]+(d*L[:, None])[:, None]*s[None, :, None]+n[:, None]*(.02+.17*L[:, None]*s[None]-.10*(L[:, None]*s[None])**2+.34*smooth(v, .12, .45)[:, None]*s[None]**.8)[..., None]
    f = P[:nl]; G = f[LEAD]; P[:nl] = f+(G+(f[:, :1]-G[:, :1])*.25-f)*LK*s[None, :, None]**1.2
    psi = LH['psi']; a = on_lid(psi, np.full(nh, .012), True, o, happy, shape=shape); n = unit(a-EC); down = unit(a-on_lid(psi, np.full(nh, .06), True, o, happy, shape=shape)); L = LH['l'][:, None]*np.interp(psi, [-34, 10, 60], [.6, 1, 1.15])[:, None]
    d = unit(n*.85+EXX*.42+down*(.9*(1-o)-.25*o)+LH['jit']); c = unit(n*.3+EXX*.3-down*.8); P[nl:] = a[:, None]+(d*L)[:, None]*s[None, :, None]+(c*L)[:, None]*(.42*s[None, :, None]**2); return P
def ball():
    """Eyeball facing +z with its colours: pupil, brown iris, dark ring, a little white at the corners."""
    nu, nv = 97, 64; th = np.linspace(0, math.pi, nv); ph = np.linspace(0, 2*math.pi, nu); T, H = np.meshgrid(th, ph, indexing='ij'); v = np.stack([np.sin(T)*np.cos(H), np.sin(T)*np.sin(H), np.cos(T)], -1).reshape(-1, 3); a = np.degrees(T).ravel(); streak = .75+.5*np.abs(np.sin(H.ravel()*23+np.sin(H.ravel()*7)*2))
    iris = np.array(dog.IRIS)*streak[:, None]*(.55+.6*smooth(-v[:, 1], -.4, .8))[:, None]; c = np.where((a < 50)[:, None], [.0015, .0012, .0012], iris); k = smooth(a, 52, 60)[:, None]; c = c*(1-k)+np.array([.004, .003, .003])*k; k = smooth(a, 67, 72)[:, None]; return v, grid(nu, nv), c*(1-k)+np.array([.36, .28, .24])*k
def nose():
    nu, nv = 129, 96; T, H = np.meshgrid(np.linspace(0, math.pi, nv), np.linspace(0, 2*math.pi, nu), indexing='ij'); v = np.stack([np.sin(T)*np.cos(H), np.sin(T)*np.sin(H), np.cos(T)], -1).reshape(-1, 3); x, y, z = v.T; a = np.abs(x)
    v = v/(np.abs(v)**2.7).sum(1, keepdims=True)**(1/2.7); w = v*[M['nose'][3]*.96, M['nose'][4]*1.02, M['nose'][5]]; w[:, 0] *= 1+.13*smooth(y, -.6, .5)-.10*smooth(-y, .3, 1); f = smooth(z, .05, .4)
    hole = np.exp(-(((a-.43)/.17)**2+((y+.16)/.20)**2)); slit = np.exp(-(((y+.30-.28*np.maximum(0, a-.45))/.10)**2))*smooth(a, .42, .55)*smooth(a, 1.0, .8); cleft = np.exp(-(x/.07)**2)*smooth(-y, -.05, .35); w -= v*(f*(.42*hole+.20*slit+.10*cleft))[:, None]; w += v*(.05*f*np.exp(-(((a-.55)/.28)**2+((y-.12)/.30)**2)))[:, None]
    dark = np.clip(f*(1.1*hole+.7*slit+.4*cleft), 0, 1)[:, None]; return w*F_['nose']+NOSE, grid(nu, nv), np.array(dog.NOSE)*(1-dark)+.0006*dark
def rim(o):
    """Skin of the lids: dark under the fur, paler along the edge, which is what shows as a line when she shuts her eyes."""
    k = ((LV < .05)[:, None]*(1-smooth(np.abs(PS), PSC-10, PSC+2))[None]).reshape(-1, 1); return np.tile(np.array(dog.LID)*(1-k)+(np.array([.045, .032, .028])*o+np.array(dog.LID_LINE)*(1-o))*k, (2, 1))
def claw_mesh():
    V, Fs, W = [], [], []; b, f, _ = ball(); b, f = b[:, :], f
    for part, tips in (('arm', ((2.2, 6.98), (3.02, 6.98), (1.45, 6.36), (3.78, 6.36))), ('hip', ((5.12, 5.92), (5.94, 5.92), (4.38, 5.34), (6.68, 5.34)))):
        for s in (1, -1):
            for x, z in tips: v = b*[.13, .15, .30]; v[:, 1] -= .10*(v[:, 2]/.3)**2; v += [s*x, .52, z]; Fs.append(f+sum(map(len, V))); V.append(v); W.append(rig.weights(v, part))
    return np.concatenate(V), np.concatenate(Fs), np.concatenate(W)
def pad_mesh():
    """Soft pads under each paw, seen when she lifts one or lies on her back."""
    V, Fs, W = [], [], []; b, f, _ = ball()
    for part, pads in (('arm', ((2.6, 4.75, .80, .72), (2.2, 6.3, .30, .42), (3.02, 6.3, .30, .42), (1.55, 5.75, .27, .38), (3.67, 5.75, .27, .38))), ('hip', ((5.5, 3.7, .80, .75), (5.12, 5.25, .30, .42), (5.94, 5.25, .30, .42), (4.48, 4.7, .27, .38), (6.57, 4.7, .27, .38)))):
        for s in (1, -1):
            for x, z, rx, rz in pads: v = b*[rx, .30, rz]+[s*x, .10, z]; Fs.append(f+sum(map(len, V))); V.append(v); W.append(rig.weights(v, part))
    return np.concatenate(V), np.concatenate(Fs), np.concatenate(W)
def biscuit():
    b, f, _ = ball(); L = [(b*[1.0, .34, .34])]+[b*.44+[x, y, 0] for x in (-.92, .92) for y in (-.30, .30)]; return np.concatenate(L), np.concatenate([f+i*len(b) for i in range(5)])

# ---------- the long tongue she licks with, and the glass it presses on ----------
TU, TV = 120, 128   # points along it and round it
def tongue_mesh(t):
    """t: rig-space description made by moves.py: 'line' (n,3) from root to tip, 'wide' (n,3) unit vectors across it, 'half' (n,) and 'thick' (n,).
    Broad and thin with a soft groove down the middle; its edges curl up a little where nothing presses on it."""
    if 'verts' in t: return t['verts']
    P, W, H, Q, cup_ = (np.asarray(t[k], float) for k in ('line', 'wide', 'half', 'thick', 'cup')); s0 = np.linspace(0, 1, len(P)); s = 1-(1-np.linspace(0, 1, TU))**1.5; at = lambda A: np.stack([np.interp(s, s0, A[:, i]) for i in range(3)], -1) if A.ndim > 1 else np.interp(s, s0, A)
    P, W, H, Q, cup_ = at(P), unit(at(W)), at(H), at(Q), at(cup_); T = unit(np.gradient(P, axis=0)); W = unit(W-(W*T).sum(1, keepdims=True)*T); N = np.cross(T, W)   # N: her taste buds' side
    a = np.linspace(0, 2*math.pi, TV, endpoint=False); x = np.cos(a); y = np.sin(a); x = np.sign(x)*np.abs(x)**.85; up = y > 0; prof = np.sign(y)*np.abs(y)**.8*np.where(up, .55, .75)-np.where(up, .34*np.exp(-(x/.20)**2), 0); y = y*(1-.45*x*x); prof = prof*(1-.45*x*x); lift = x*x; groove = np.where(up, .34*np.exp(-(x/.20)**2), 0)*smooth(s, .55, .92)[:, None]
    return (P[:, None]+W[:, None]*(H[:, None]*x)[..., None]+N[:, None]*(Q[:, None]*(prof+groove)+cup_[:, None]*H[:, None]*(lift-.35))[..., None]).reshape(-1, 3)
PAD, PALE = np.array([.095, .052, .048]), np.array([.235, .125, .112])   # a pad goes pale where the glass squeezes it
def _tube():
    i, j = np.meshgrid(np.arange(TU-1), np.arange(TV), indexing='ij'); a = (i*TV+j).ravel(); b = (i*TV+(j+1) % TV).ravel(); return np.stack([a, b, b+TV, a+TV], -1)
TONGUE_F = _tube()
def tongue_col(press):
    """Pink, darker in the groove and towards the root, paler where the glass squeezes the blood out of it."""
    a = np.linspace(0, 2*math.pi, TV, endpoint=False); x = np.cos(a); up = np.sin(a) > 0; s = 1-(1-np.linspace(0, 1, TU))**1.5; g = np.where(up, np.exp(-(x/.17)**2), 0); blot = 1+.10*np.sin(s*17+1.3)[:, None]*np.sin(x*4+s[:, None]*9)[:, :]; c = np.array([.50, .078, .092])*(blot*(1-.50*g[None]*(1-smooth(s, .60, .95))[:, None])*(.50+.50*smooth(s, .10, .55))[:, None])[..., None]
    e = np.where(up, .35+.65*np.abs(x)**3, 1.)[None, :, None]; c = c*np.array([1, .86, .88])**e; p = np.asarray(press).reshape(TU, TV, 1)*(1-.5*g[None, :, None]); return np.clip(c*(1-p)+np.array([.60, .155, .165])*p, 0, .95).reshape(-1, 3)

def splay(v, w, pose):
    """Toes spread as a paw takes her weight: pose['splay'] = {side: (wider, flatter, longer)}, on the shape at rest."""
    for n, k in pose.get('splay', {}).items():
        if any(k): c = np.array([2.6 if n == 'L' else -2.6, .1, 4.9]); q = w[:, rig.IX['paw'+n]]; q = q.reshape(q.shape+(1,)*(v.ndim-1)); v = v+(v-c)*q*np.array(k, float)
    for n, a in pose.get('curl', {}).items():
        if a: q = w[:, rig.IX['paw'+n]]; v = v+(hooked(v, a)-v)*q.reshape(q.shape+(1,)*(v.ndim-1))
    return v
KNUCKLE, TOES, MIDDLE = 4.0, 1.5, .5   # where a front paw starts to bend, over what length, and the height that keeps its length
def hooked(v, deg):
    """A front paw curled over an edge: from the knuckles on it follows an arc, toes down."""
    a = math.radians(deg); z, h = v[..., 2]-KNUCKLE, v[..., 1]-MIDDLE; t = np.clip(z/TOES, 0, 1)*a; r = TOES/a; on = np.maximum(0, z-TOES); u = v.copy(); m = z > 0; u[..., 2] = np.where(m, KNUCKLE+r*np.sin(t)+on*np.cos(t)+h*np.sin(t), u[..., 2]); u[..., 1] = np.where(m, MIDDLE-r*(1-np.cos(t))-on*np.sin(t)+h*np.cos(t), u[..., 1]); return u
def pulled(v, w, pose, root=None):
    """What her weight does to her front legs once they are in place. root: where each hair grows, so that hairs keep their own length.
    pose['ledge'] = {side: (a point on the edge, up, how high a paw may rise above it)}: the back of the paw is pressed down on the edge, and wider for it.
    pose['long'] = {side: (wrist, direction to the shoulder, how many times as long)}."""
    for n, (at, up, top) in pose.get('ledge', {}).items():
        q = w[:, rig.IX['paw'+n]]+w[:, rig.IX['elb'+n]]; q = q.reshape(q.shape+(1,)*(v.ndim-1)); h = np.maximum(0, (v-at)@up)[..., None]; low = top*np.tanh(h/top); side = np.cross(up, [0, 0, 1.]); v = v+q*(up*(low-h)+side*((v-at)@side)[..., None]*.22*np.minimum(1, h-low))
    for n, (at, u, k) in pose.get('long', {}).items(): r = v if root is None else root; q = w[:, rig.IX['arm'+n]]+w[:, rig.IX['elb'+n]]; d = np.maximum(0, (r-at)@u)*q*(k-1); v = v+(d[:, None]*u).reshape((len(v),)+(1,)*(v.ndim-2)+(3,))
    return v
def sole(J):
    """Under her right front paw the white of the toes ends round each toe in a ragged edge, not in a straight line. Only the underside: from above the marking is as it was."""
    if not dog.ODD_LEGS: return J
    r = np.random.default_rng(12); toe = lambda p: np.min([np.hypot((np.abs(p[:, 0])-x)/.54, (p[:, 2]-z)/.84) for x, z in ((2.2, 6.42), (3.02, 6.42), (1.52, 5.92), (3.7, 5.92))], 0)
    v = J['v_arm']; under = (v[:, 0] < 0)*smooth(v[:, 1], .55, .25)*(v[:, 2] > 3.2); ragged = .13*np.sin(v[:, 0]*23+v[:, 2]*5)+.09*np.sin(v[:, 0]*41-v[:, 2]*13); k = smooth(toe(v)+ragged, 1.10, .92)[:, None]; c = np.array([.016, .013, .012])*(1-k)+np.array([.72, .56, .49])*k; J['skin_arm'] = J['skin_arm']*(1-under[:, None])+c*under[:, None]
    p = J['P'][:, 0]; m = (J['part'] == 1) & (p[:, 0] < 0) & (p[:, 1] < .30) & (p[:, 2] > 3.2); w = toe(p[m])+r.normal(0, .13, m.sum()) < 1.03; col = J['col'].copy(); n = m.sum(); col[m] = np.where(w[:, None], np.array([.82, .78, .72])*r.uniform(.8, 1.06, (n, 1)), np.array([.0098, .0080, .0076])*np.exp(r.normal(0, .3, (n, 1)))); J['col'] = col; return J
def hind_marks(J, xP, xcol, xpart):
    """The rule for her white front leg goes by place, so it also whitens the inside of the haunch and the belly right behind that leg. Sitting, the leg hides it; hanging, it shows. Here that skin and hair are black down to her white foot, as on her other side.
    -> {'coat', 'hip', 'body', 'shins'}: the colours for a pose with 'bare_haunch'."""
    if not dog.ODD_LEGS: return dict(coat=J['col'], hip=J['skin_hip'], body=J['skin_body'], shins=xcol)
    r = np.random.default_rng(21); black = lambda n: np.array([.0098, .0080, .0076])*np.exp(r.normal(0, .3, (n, 1)))
    def spill(p, wob): return (p[:, 0] > .5) & (p[:, 0] < 4.8) & (p[:, 1] < 6.4) & (p[:, 2] > 1.4) & (p[:, 1] > 2.12+wob*(.10*np.sin(p[:, 0]*9+1)+.07*np.sin(p[:, 0]*21)+r.normal(0, .20, len(p))))
    p = J['P'][:, 0]; col = J['col'].copy(); m = np.isin(J['part'], (0, 2)) & (col[:, 0] > .3) & spill(p, 1); col[m] = black(m.sum()); out = {'coat': col}
    for part in ('hip', 'body'): v = J['v_'+part]; k = (v[:, 0] > .3)*(v[:, 0] < 4.8)*(v[:, 1] < 6.4)*(v[:, 2] > 1.4)*smooth(v[:, 1], 1.95, 2.35); c = J['skin_'+part]; out[part] = c*(1-k[:, None])+np.minimum(c, [.016, .013, .012])*k[:, None]
    x = xcol.copy(); m = (xpart == 2) & (x[:, 0] > .3) & spill(xP[:, 0], 1); x[m] = black(m.sum()); out['shins'] = x; return out
class Figure:
    """Her finished parts at rest, and move(pose) for where each of them goes."""
    MIR = np.array([-1, 1, 1])
    def __init__(s, J, thin=1):
        s.J = J; s.keep = np.arange(len(J['P'])) if thin == 1 else np.sort(np.random.default_rng(1).choice(len(J['P']), len(J['P'])//thin, replace=False)); k = s.keep
        s.P, s.part, s.kind, s.tail = J['P'][k], J['part'][k], J['kind'][k], J['tail'][k].astype(bool); s.W = np.empty((len(k), len(rig.NAMES)))
        for i, p in enumerate(('body', 'arm', 'hip', 'tail')): q = s.part == i; s.W[q] = rig.weights(s.P[q, 0], p)
        s.SW = {p: rig.weights(J['v_'+p], p) for p in ('body', 'arm', 'hip', 'tail')}; s.eye, s.eye_f, s.eye_c = ball(); s.nose, s.nose_f, s.nose_c = nose()
        s.claw, s.claw_f, s.claw_w = claw_mesh(); s.pad, s.pad_f, s.pad_w = pad_mesh(); s.tongue = s.eye*[.85, .20, 1.5]+[0, 17.0, 5.95]; s.shins()
    def claws(s, k):
        """Her claws, those of the front paws k times as long and a little thicker when she digs them in."""
        if k == 1: return s.claw
        v = s.claw.reshape(16, -1, 3); back = np.array([0, 0, 1])*v[..., 2].min(1)[:, None, None]; m = v.mean(1, keepdims=True)*[1, 1, 0]+back; return np.concatenate([((v-m)*[1+.35*(k-1), 1+.35*(k-1), k]+m)[:8], v[8:]]).reshape(-1, 3)
    def shins(s, N=9000):
        """More short hair for her wrists and shins, where a stretched leg would show bare skin. It has no length until a leg is stretched."""
        r = np.random.default_rng(8); s.xP, s.xW, s.xcol, s.xpart, s.lay = [], [], [], [], {}
        for i, part, bone in ((1, 'arm', 'paw'), (2, 'hip', 'foot')):
            v, f = s.J['v_'+part], s.J['f_'+part]; w = s.SW[part]; w = w[:, rig.IX[bone+'L']]+w[:, rig.IX[bone+'R']]; c = v[f]; a = np.linalg.norm(np.cross(c[:, 1]-c[:, 0], c[:, 2]-c[:, 0]), axis=1)*np.clip(4*w[f].mean(1)*(1-w[f].mean(1)), 0, 1)**.6; mid = c.mean(1); a = a if part == 'arm' else np.maximum(a, np.linalg.norm(np.cross(c[:, 1]-c[:, 0], c[:, 2]-c[:, 0]), axis=1)*smooth(mid[:, 1], 5.4, 4.0)*smooth(mid[:, 2], -1.6, .4)*(1-w[f].mean(1)))   # and the front of the haunch, hidden behind her front leg when she sits
            k = r.choice(len(f), N, p=a/a.sum()); q = r.random((N, 2)); q = np.where(q.sum(1, keepdims=True) > 1, 1-q, q); root = c[k, 0]+(c[k, 1]-c[k, 0])*q[:, :1]+(c[k, 2]-c[k, 0])*q[:, 1:]
            s.lay[i] = f[k], np.c_[1-q.sum(1), q], r.uniform(.8, 1.35, N), r.normal(0, .16, (N, 3)), root; m = (s.J['part'] == i) & (s.J['kind'] == 0); P, col = s.J['P'][m], s.J['col'][m]; near = np.empty(N, int)
            for a in range(0, N, 250): near[a:a+250] = ((root[a:a+250, None]-P[None, :, 0])**2).sum(2).argmin(1)
            d = P[near]-P[near, :1]; ln = np.linalg.norm(np.diff(d, axis=1), axis=2).sum(1); s.xP.append(root[:, None]+d*(r.uniform(.95, 1.5, N)/np.maximum(ln, .2))[:, None, None]); s.xcol.append(col[near]); s.xW.append(rig.weights(root, part)); s.xpart.append(np.full(N, i))
        v, f = s.J['v_body'], s.J['f_body']; c = v[f].mean(1); a = np.linalg.norm(np.cross(v[f[:, 1]]-v[f[:, 0]], v[f[:, 2]]-v[f[:, 0]]), axis=1)*smooth(c[:, 1], 12.2, 14)*smooth(c[:, 1], 18.6, 17)*smooth(c[:, 2], .8, -.8); k = r.choice(len(f), 5000, p=a/a.sum()); root = c[k]+r.normal(0, .06, (5000, 3)); m = (s.J['part'] == 0) & (s.J['kind'] == 0) & (np.abs(s.J['P'][:, 0, 1]-15.4) < 4) & (s.J['P'][:, 0, 2] < 1.5); P, col = s.J['P'][m], s.J['col'][m]; near = np.concatenate([((root[a:a+200, None]-P[None, :, 0])**2).sum(2).argmin(1) for a in range(0, 5000, 200)])   # and a ruff for the nape, where the neck shows from behind
        d = P[near]-P[near, :1]; ln = np.linalg.norm(np.diff(d, axis=1), axis=2).sum(1); d = d*(r.uniform(2.4, 4.0, 5000)/np.maximum(ln, .3))[:, None, None]+(np.array([0, -.25, -.9])*np.linspace(0, 1, SEG)[:, None]**1.3)[None]; s.xP.append(root[:, None]+d); s.xcol.append(col[near]); s.xW.append(rig.weights(root, 'body')); s.xpart.append(np.full(5000, 0))
        s.xP, s.xW, s.xcol, s.xpart = (np.concatenate(a) for a in (s.xP, s.xW, s.xcol, s.xpart)); s.xrad = np.full(len(s.xP), .0175); s.hind = hind_marks(s.J, s.xP, s.xcol, s.xpart)
    def shin_hair(s, pose, ground, g, out):
        import moves
        if not pose.get('shins'): return None   # only the moves of moves.py; the first ones stay as they were
        size = np.zeros(len(s.xP))
        for i, bone in ((1, 'paw'), (2, 'foot')):
            for m, n in ((s.xP[:, 0, 0] > 0, 'L'), (s.xP[:, 0, 0] < 0, 'R')): size[m & (s.xpart == i)] = smooth(np.linalg.norm(pose.get(bone+n+'_t', (0, 0, 0))), .5, 2.4) if i == 2 or n not in pose.get('long', {}) else smooth(pose['long'][n][2], 1.05, 1.35)
        size[s.xpart == 0] = pose.get('ruff', 0)
        if not size.any(): return None
        P = s.xP[:, :1]+(s.xP-s.xP[:, :1])*np.maximum(size, .01)[:, None, None]; P = rig.strands(splay(P, s.xW, pose), s.xW, pose, None, None, ground); M = rig.matrices(pose); t = np.linspace(0, 1, SEG)[None, :, None]
        for i, part, a, b in ((1, 'arm', 'elb', 'paw'), (2, 'hip', 'hip', 'foot')):   # laid afresh on the stretched skin, down the leg
            f, w, ln, jit, rest = s.lay[i]; q = s.xpart == i; v = out[part]; F = s.J['f_'+part]; c = np.cross(v[F[:, 1]]-v[F[:, 0]], v[F[:, 2]]-v[F[:, 0]]); n = np.zeros_like(v); [np.add.at(n, F[:, j], c) for j in range(3)]; n = unit((unit(n)[f]*w[..., None]).sum(1)); root = (v[f]*w[..., None]).sum(1)
            go = {m: M[b+m][0]@np.array(rig.BONES[b+m][1])+M[b+m][1]-M[a+m][0]@np.array(rig.BONES[a+m][1])-M[a+m][1] for m in 'LR'}; d = unit(np.where(rest[:, :1] > 0, go['L'], go['R'])); d = unit(d-(d*n).sum(1, keepdims=True)*n+jit); L = (ln*size[q])[:, None, None]; P[q] = root[:, None]+d[:, None]*t*L+n[:, None]*(.02+.20*t*L*(1-.35*t))
        return P if g is None else moves.flatten(P.reshape(-1, 3), g, pose, np.repeat(s.xW, SEG, 0), hair=True).reshape(P.shape)
    def move(s, pose, lag=None):
        """-> {part: points}. 'glass' in a pose is how far forward the glass stands; 'fly': no floor under her."""
        import moves
        hr, ht = rig.matrices(pose)['head']; happy = pose.get('happy', 0); shape = (pose.get('arch', 0), pose.get('bliss', 0)); gz = pose.get('gaze', (0, 0)); ground = not pose.get('fly'); g = pose.get('glass'); out = {}
        def solid(v, w, lay=.07):
            v = splay(v, w, pose); R, t = rig.blend(w, pose); v = pulled(np.einsum('nij,nj->ni', R, v)+t, w, pose); v = rig.floor(v) if ground else v; return v if g is None else moves.flatten(v, g, pose, w, lay)
        for p in s.SW: out[p] = solid(s.J['v_'+p], s.SW[p])
        if g is not None: out['body'] = moves.flatten(moves.knead(out['body'], s.J['v_body'], s.SW['body'], pose), g, pose, s.SW['body']*0, .07)
        out['claw'] = solid(s.claws(pose.get('claws', 1)), s.claw_w, .12); R, t = rig.blend(s.pad_w, pose); v = np.einsum('nij,nj->ni', R, splay(s.pad, s.pad_w, pose))+t; v = rig.floor(v) if ground else v; out['pads'], squeezed = (v, np.zeros(len(v))) if g is None else moves.press_pads(moves.flatten(v, g, pose, s.pad_w, clip=False), g); out['pads_c'] = PAD*(1-squeezed[:, None])+PALE*squeezed[:, None]; R, t = rig.matrices(pose)['jaw']; jaw = pose.get('jaw', (0, 0, 0))[0]; out['tongue'] = (s.tongue-[0, 0, .9*max(0, 1-jaw/6)])@R.T+t
        P = rig.strands(splay(s.P, s.W, pose), s.W, pose, lag, s.kind == 3, ground); P = pulled(P, s.W, pose, P[:, 0]); P = P if g is None or not pose.get('knead') else moves.knead(P.reshape(-1, 3), np.repeat(s.P[:, 0], P.shape[1], 0), np.repeat(s.W, P.shape[1], 0)*np.repeat(s.part == 0, P.shape[1])[:, None], pose).reshape(P.shape); out['coat'] = P if g is None else moves.flatten(P.reshape(-1, 3), g, pose, np.repeat(s.W, P.shape[1], 0), hair=True).reshape(P.shape)
        head = lambda v: v@hr.T+ht; tw = pose.get('sniff', 0); bp = pose.get('boop', 0); out['nose'] = head((s.nose-NOSE)*[1+.10*tw+.52*bp, 1-.04*tw-.10*bp, 1]+NOSE+[0, .10*tw, .02*tw]); out['nose'] = out['nose'] if g is None else moves.clamp(out['nose'], g); LF = []
        for i, m in enumerate((np.ones(3), s.MIR)):
            o = pose.get('open', 1); o = o if np.isscalar(o) else o[i]; G = rig.euler((-gz[1]+1.5, gz[0]+m[0]*(7-pose.get('cross', 0)), 0)); out[f'eye{i}'] = head(EC*m+(s.eye@G.T)*ER); out[f'lid{i}'] = head(lid_mesh(o, happy, shape)*m); out[f'open{i}'] = min(1, max(0, o)); LF.append(head(lid_fur(o, happy, shape)*m))
        out['shins'] = s.shin_hair(pose, ground, g, out); out['lidfur'] = np.concatenate(LF); out['lick'] = out['lick_c'] = None
        if pose.get('tongue') is not None:
            v = tongue_mesh(pose['tongue']); press = np.zeros(len(v)) if g is None else smooth(moves.to_cam(v)[:, 2], g-.10, g-.02); out['lick'] = v if g is None else moves.clamp(v, g); out['lick_c'] = pose['tongue']['col'] if 'col' in pose['tongue'] else np.c_[tongue_col(press*pose['tongue'].get('press', 0)), 1-press*pose['tongue'].get('press', 0)]   # the fourth number: how wet it shines
        return out
