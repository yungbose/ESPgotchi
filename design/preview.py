"""Draw Lebu's poses in a moment, without Blender: skins and a thin coat, z-buffered by a few lines of C. For timing and silhouette, not for looks.
python3 preview.py OUT.mp4|OUT.png JOB[,JOB...] [--fps 30] [--cols 8] [--size 240] [--thin 6] [--marks]     JOB as in lebu.py; near:come:* means every frame
--marks draws the close-up numbers (near_t) over the picture."""
import argparse, ctypes, glob, hashlib, math, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import dress, moves, rig
C = r'''
#include <math.h>
static float mn(float a,float b){return a<b?a:b;} static float mx(float a,float b){return a>b?a:b;}
void tris(const float*v,const float*c,const int*f,int n,float*z,float*o,int S){
 for(int i=0;i<n;i++){const float*a=v+3*f[3*i],*b=v+3*f[3*i+1],*d=v+3*f[3*i+2]; if(a[2]<-900||b[2]<-900||d[2]<-900)continue;
  float A=(b[0]-a[0])*(d[1]-a[1])-(b[1]-a[1])*(d[0]-a[0]); if(fabsf(A)<1e-6f)continue;
  int x0=mx(0,floorf(mn(a[0],mn(b[0],d[0])))),x1=mn(S-1,ceilf(mx(a[0],mx(b[0],d[0])))),y0=mx(0,floorf(mn(a[1],mn(b[1],d[1])))),y1=mn(S-1,ceilf(mx(a[1],mx(b[1],d[1]))));
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){float p=((b[0]-x)*(d[1]-y)-(b[1]-y)*(d[0]-x))/A,q=((d[0]-x)*(a[1]-y)-(d[1]-y)*(a[0]-x))/A,r=1-p-q; if(p<0||q<0||r<0)continue;
   float w=p*a[2]+q*b[2]+r*d[2]; int k=y*S+x; if(w<=z[k])continue; z[k]=w; for(int j=0;j<3;j++)o[4*k+j]=p*c[3*f[3*i]+j]+q*c[3*f[3*i+1]+j]+r*c[3*f[3*i+2]+j]; o[4*k+3]=1;}}}
void lines(const float*v,const float*c,int n,int m,float*z,float*o,int S,float alpha,float bias){
 for(int i=0;i<n;i++)for(int s=0;s<m-1;s++){const float*a=v+3*(i*m+s),*b=a+3,*ca=c+3*(i*m+s),*cb=ca+3; if(a[2]<-900||b[2]<-900)continue; int L=ceilf(mx(fabsf(b[0]-a[0]),fabsf(b[1]-a[1]))); if(L<1)L=1; if(L>4000)continue;
  for(int t=0;t<L;t++){float u=(float)t/L; int x=a[0]+(b[0]-a[0])*u,y=a[1]+(b[1]-a[1])*u; if(x<0||y<0||x>=S||y>=S)continue; float w=a[2]+(b[2]-a[2])*u+bias; int k=y*S+x; if(w<z[k])continue; if(alpha>.8)z[k]=w;
   for(int j=0;j<3;j++)o[4*k+j]=o[4*k+j]*(1-alpha)*(o[4*k+3]>0)+(ca[j]+(cb[j]-ca[j])*u)*(o[4*k+3]>0?alpha:1); o[4*k+3]=1;}}}
'''
def lib():
    """The C above, compiled once into .work. Built under a name of its own and then moved into place, so two runs never share a half-written file."""
    so = f"{HERE}/.work/preview_{hashlib.md5(C.encode()).hexdigest()[:10]}.so"
    if not os.path.exists(so):
        os.makedirs(HERE+'/.work', exist_ok=True)
        with tempfile.TemporaryDirectory(dir=HERE+'/.work') as d: open(d+'/p.c', 'w').write(C); subprocess.run(['cc', '-O3', '-ffast-math', '-shared', '-fPIC', '-o', d+'/p.so', d+'/p.c'], check=True); os.replace(d+'/p.so', so)
    return ctypes.CDLL(so)
L = lib(); fp = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_float)); ip = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_int)); f4 = lambda a: np.ascontiguousarray(a, 'f')
LAMP = [((-3., 4.6, 5.4), (1, .95, .88), .75, .5), ((0, 1.2, 6), (1, 1, 1), .30, .1), ((4.6, 2.6, -2.2), (1, .42, .12), 1.0, 1.1), ((-4.6, 2.8, -2.2), (.16, .42, 1), 1.0, 1.1), ((0, 5.4, -2.6), (1, .95, .85), .35, .5)]
def tri(f): return f if f.shape[1] == 3 else np.concatenate([f[:, [0, 1, 2]], f[:, [0, 2, 3]]])
class Painter:
    def __init__(s, thin=6):
        J = dict(np.load(max(glob.glob(HERE+f"/.work/groom_{os.environ.get('DOG', 'lebu')}_*.npz"), key=os.path.getmtime))); dress.FACE_R = np.load(HERE+'/.work/face_r.npy') if os.path.exists(HERE+'/.work/face_r.npy') else np.full((len(dress.PS), len(dress.TH)), 1.6); J = dress.sole(J); s.F = dress.Figure(J, thin); s.J = J; s.col = J['col'][s.F.keep]; s.thin = thin
    def draw(s, job, size=480, bg=(16, 16, 20)):
        kind, *v = job.split(':'); pose, lag, tail, yaw, pitch = rig.job(kind, *[rig.number(x) for x in v]); G = s.F.move(pose, lag); S = size*2; z = np.full(S*S, -1e9, 'f'); o = np.zeros((S*S, 4), 'f'); k = S/480; by = np.array(pose.get('light', (0, 0, 0)), float); D = moves.D
        a, b = math.radians(yaw), math.radians(pitch); RY = np.array([[math.cos(a), 0, -math.sin(a)], [0, 1, 0], [math.sin(a), 0, math.cos(a)]]); RX = np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]]); V = RX@RY; eye = V.T@np.array([0, 0, D])+[0, moves.TY, 0]
        def proj(p): q = (p-[0, moves.TY, 0])@V.T; w = np.maximum(D-q[:, 2], 1e-3); r = np.stack([240*k+q[:, 0]*826.7/w*k, 240*k-q[:, 1]*826.7/w*k, q[:, 2]], -1); r[q[:, 2] > D-2, 2] = -999; return f4(r)
        def light(p, n, col, spec, hair=False):
            e = dress.unit(eye-p); out = col*.10
            for d, c, dif, sp in LAMP:
                l = dress.unit(np.array(d)*10+by-p); h = dress.unit(l+e)
                if hair: t = n; a_ = np.sqrt(np.maximum(0, 1-(t*l).sum(1)**2)); q = np.sqrt(np.maximum(0, 1-(t*h).sum(1)**2))**60; g = s.hn; w = np.clip((g*l).sum(1)*.7+.3, 0, 1)
                else: a_ = np.clip((n*l).sum(1), 0, 1); q = np.clip((n*h).sum(1), 0, 1)**50; w = 1
                out = out+(col*(a_*w*dif*.8)[:, None]+(q*w*sp*spec)[:, None])*np.array(c)
            return f4(out)
        def mesh(p, f, col, spec):
            nonlocal z, o
            f = tri(f); n = np.zeros_like(p); c = np.cross(p[f[:, 1]]-p[f[:, 0]], p[f[:, 2]]-p[f[:, 0]]); [np.add.at(n, f[:, i], c) for i in range(3)]; n = dress.unit(n); L.tris(fp(proj(p)), fp(light(p, n*np.sign((n*(eye-p)).sum(1, keepdims=True)), np.broadcast_to(col, p.shape), spec)), ip(np.ascontiguousarray(f, np.int32)), len(f), fp(z), fp(o), S)
        J = s.J; col, xcol = s.col, s.F.xcol
        if pose.get('bare_haunch'): h = s.F.hind; J = dict(J, skin_hip=h['hip'], skin_body=h['body']); col, xcol = h['coat'][s.F.keep], h['shins']
        if kind != 'tail':
            for p in ('body', 'arm', 'hip'): mesh(G[p], J['f_'+p], J['skin_'+p], .02)
            v = J['v_body'][J['f_body']]; d = rig.lip_line(v[..., 0])-v[..., 1]; m = (d > 0).any(1) & (d <= 0).any(1) & (v[..., 2].min(1) > 3.4) & (np.abs(v[..., 0]).max(1) < 1.84); mesh(G['body']+dress.unit(eye-G['body'])*.02, J['f_body'][m], np.array([.055, .010, .010]), .02)   # inside her mouth
            zb, ob = z, o; z = np.full(S*S, -1e9, 'f'); o = np.zeros((S*S, 4), 'f'); [mesh(G[f'eye{i}'], s.F.eye_f, s.F.eye_c, .0) for i in (0, 1)]; ze = z; z, o = zb, ob   # the eyeballs alone, so a highlight knows what covers it
            for i in (0, 1): mesh(G[f'eye{i}'], s.F.eye_f, s.F.eye_c, .0); mesh(G[f'lid{i}'], dress.LID_F, dress.rim(G[f'open{i}']), .02)
            hr = rig.matrices(pose)['head'][0]; gl = [(G[f'eye{i}'].mean(0)+dress.ER*dress.unit(dress.unit(eye-G[f'eye{i}'].mean(0))+np.array([-.28, .42, .25]))) for i in (0, 1) if G[f'open{i}'] > .2]
            mesh(G['nose'], s.F.nose_f, s.F.nose_c, .12); mesh(G['pads'], s.F.pad_f, G['pads_c']*1.7, .05); mesh(G['claw'], s.F.claw_f, np.array([.03, .02, .02]), .1)
            if G['lick'] is None: mesh(G['tongue'], s.F.eye_f, np.array([.45, .13, .13]), .1)
            else: mesh(G['lick'], dress.TONGUE_F, G['lick_c'][:, :3], .25*G['lick_c'][:, 3])
        if tail: mesh(G['tail'], J['f_tail'], J['skin_tail'], .02)
        P = G['coat']; m = np.ones(len(P), bool) if tail and kind != 'tail' else s.F.tail if kind == 'tail' else ~s.F.tail; P = P[m]; n = P.shape[1]; T = dress.unit(np.gradient(P, axis=1)); mid = P[:, 0]; ctr = np.zeros_like(P)
        s.hn = np.repeat(dress.unit(P[:, 1]-P[:, 0]+(P[:, 0]-P.mean((0, 1)))*.12), n, 0); c = np.repeat(col[m], n, 0)*np.tile(np.linspace(.55, 1.15, n), len(P))[:, None]; sp = np.repeat(np.where(col[m, 0] > .3, .10, .16), n); q = P.reshape(-1, 3); cc = light(q, T.reshape(-1, 3), c, sp, True); L.lines(fp(proj(q)), fp(cc), len(P), n, fp(z), fp(o), S, ctypes.c_float(.75), ctypes.c_float(.05))
        if G['shins'] is not None: q = G['shins']; t = dress.unit(np.gradient(q, axis=1)); s.hn = np.repeat(dress.unit(q[:, 1]-q[:, 0]+(q[:, 0]-q.mean((0, 1)))*.1), n, 0); L.lines(fp(proj(q.reshape(-1, 3))), fp(light(q.reshape(-1, 3), t.reshape(-1, 3), np.repeat(xcol, n, 0), .1, True)), len(q), n, fp(z), fp(o), S, ctypes.c_float(.75), ctypes.c_float(.05))
        if kind != 'tail': q = G['lidfur']; t = dress.unit(np.gradient(q, axis=1)); s.hn = np.repeat(t[:, 0], n, 0); L.lines(fp(proj(q.reshape(-1, 3))), fp(light(q.reshape(-1, 3), t.reshape(-1, 3), np.full((len(q)*n, 3), .012), .08, True)), len(q), n, fp(z), fp(o), S, ctypes.c_float(.6), ctypes.c_float(.02))
        if kind != 'tail':
            for g in gl:
                x, y, w = proj(g[None])[0]; r = .24*826.7/(D-w)*k; Y, X = np.mgrid[max(0, int(y-r)):max(0, min(S, int(y+r)+1)), max(0, int(x-r)):max(0, min(S, int(x+r)+1))]; q = ((X-x)**2+(Y-y)**2 < r*r) & (np.abs(z-ze).reshape(S, S)[Y, X] < .02); o.reshape(S, S, 4)[Y[q], X[q]] = 1.3
        a = o.reshape(size, 2, size, 2, 4).mean((1, 3)); rgb = np.clip(a[..., :3]*1.25, 0, None); rgb = (rgb/(rgb+.35)*1.30)**(1/2.0)*255; im = np.array(bg)*(1-a[..., 3:])+np.clip(rgb, 0, 255)*np.minimum(1, a[..., 3:]*1); return Image.fromarray(np.clip(im, 0, 255).astype('u1'))
def marks(im, job):
    """What the app is told touches the glass."""
    _, part, f = job.split(':'); n = moves.touch(part, rig.number(f)); k = im.width/480; d = ImageDraw.Draw(im); x, y, h, dp, a, pr = n[:6]
    if pr: a /= 1000; u = np.array([math.cos(a), math.sin(a)]); w = np.array([-u[1], u[0]]); t = np.linspace(0, 6.28, 40); P = np.array([x, y])+np.outer(np.cos(t)*dp, u)+np.outer(np.sin(t)*h, w); d.line([tuple(p*k) for p in P], fill=(80, 255, 120), width=2); d.line([(x*k, y*k), tuple((np.array([x, y])+u*dp*1.5)*k)], fill=(80, 255, 120), width=2)
    for i in (6, 10):
        x, y, r, pr = n[i:i+4]
        if pr: d.ellipse([(x-r)*k, (y-r)*k, (x+r)*k, (y+r)*k], outline=(255, 220, 60), width=2)
    x, y, r, am = n[14:18]
    if am: d.ellipse([(x-r)*k, (y-r)*k, (x+r)*k, (y+r)*k], outline=tuple(int(c*am/1000) for c in (120, 200, 255)), width=2)
    x, y = n[18:20]; d.ellipse([(x-4)*k, (y-4)*k, (x+4)*k, (y+4)*k], outline=(255, 80, 80), width=2); return im
def lcd(turned=0, down=0, wide=7):
    """The screen behind her as the app draws it with nothing on the LCD (lcd.c): a green opening 312 px square at (84, 84), a dark rim 7 px wide inside its edge, black outside.
    turned: 180 for the device held upside down. down: moved so many rows. 480 x 480 x 3."""
    y, x = np.mgrid[0:480, 0:480].astype(float); inside = lambda a, r: (np.hypot(np.maximum(0, np.abs(x-239.5)-(156-a-r)), np.maximum(0, np.abs(y-239.5)-(156-a-r))) < r) & (np.abs(x-239.5) < 156-a) & (np.abs(y-239.5) < 156-a); d = x+y+1-480; k = np.where(d < 0, -d*20, d*31)/256; o = np.zeros((480, 480, 3)); o[inside(0, 26)] = np.stack([20+k, 20+k, 22+k*1.06], -1)[inside(0, 26)]
    g = np.array([167, 178, 139.])*(1-.043*(((x-84) % 8 < 1)*1.+((y-84) % 8 < 1)*1.))[..., None]; g = g*(1-np.clip((129.5-y)*107/(46*255), 0, 1))[..., None]; m = inside(wide, 19); o[m] = g[m]
    if turned: o = o[::-1, ::-1]
    return np.concatenate([np.zeros((max(0, down), 480, 3)), o[max(0, -down):480-max(0, down)], np.zeros((max(0, -down), 480, 3))])
RIM = 48; LEDGE = -39   # hang/dangle holds the rim at this row of its picture; the turned LCD moved so that its rim is there
def frames(spec):
    out = []
    for j in spec.split(','):
        if j.endswith(':*'): kind, part, _ = j.split(':'); out += [f'{kind}:{part}:{f}' for f in range(moves.PARTS[kind][part][0] if kind in moves.PARTS else rig.CLIPS[part][0])]
        else: out.append(j)
    return out
def sheet(ims, cols, labels=None):
    w, h = ims[0].size; S = Image.new('RGB', (cols*w, -(-len(ims)//cols)*h)); [S.paste(im, (i % cols*w, i//cols*h)) for i, im in enumerate(ims)]; d = ImageDraw.Draw(S); [d.text((i % cols*w+4, i//cols*h+3), str(t), fill=(255, 210, 90)) for i, t in enumerate(labels or [])]; return S
def film(ims, path, fps, loops=1):
    p = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % ims[0].size, '-r', str(fps), '-i', '-', '-pix_fmt', 'yuv420p', '-crf', '16', path], stdin=subprocess.PIPE); [p.stdin.write(im.convert('RGB').tobytes()) for _ in range(loops) for im in ims]; p.stdin.close(); assert p.wait() == 0
if __name__ == '__main__':
    a = argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('jobs'); a.add_argument('--fps', type=float, default=30); a.add_argument('--cols', type=int, default=8); a.add_argument('--size', type=int, default=240); a.add_argument('--thin', type=int, default=6); a.add_argument('--loops', type=int, default=1); a.add_argument('--marks', action='store_true'); a.add_argument('--every', type=int, default=1); a = a.parse_args(); P = Painter(a.thin); J = frames(a.jobs)[::a.every]; I = [P.draw(j, a.size) for j in J]
    if a.marks: I = [marks(i, j) if j[:4] == 'near' else i for i, j in zip(I, J)]
    film(I, a.out, a.fps, a.loops) if a.out.endswith('.mp4') else sheet(I, min(a.cols, len(I)), [j.split(':', 1)[1] for j in J]).save(a.out, quality=88)
