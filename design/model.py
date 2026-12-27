"""One definition of the dog, shared by the Blender renders and the live block model. What makes her look like herself is in
dogs/lebu.py; DOG=NAME in the environment picks another card.
Units: x right (her left), y up, z towards the viewer. Parts: name,x,y,z,rx,ry,rz,rotation."""
import importlib.util, math, os
DOGS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dogs'); CARD = os.path.join(DOGS, os.environ.get('DOG', 'lebu')+'.py')
def _card(path, **given):
    spec = importlib.util.spec_from_file_location(os.path.basename(path)[:-3]+'_card', path); m = importlib.util.module_from_spec(spec); vars(m).update(given); spec.loader.exec_module(m); return m
dog = _card(DOGS+'/lebu.py')
if os.path.basename(CARD) != 'lebu.py':     # another dog says only where it differs; LEBU is there for it to start from
    _l = dog; dog = _card(CARD, LEBU=_l); [setattr(dog, k, v) for k, v in vars(_l).items() if not hasattr(dog, k)]
def both(n, x, y, z, a, b, c, r=0): return [[n, x, y, z, a, b, c, r], [n, -x, y, z, a, b, c, -r]]
TAIL = [["tail",6.6,4.5,-5,1.7,2.4,1.7,-40],["tail",9.4,7.6,-5.4,1.7,3,1.7,-25],["tail",10.4,11.6,-5.2,1.7,2.8,1.6,8],["tail",9.4,15,-4.8,1.4,2.2,1.3,30]]
MODELS = {
 'toy': dict(neck=(0, 14.5, .4), eye=(3.55, 20.2, 5.75, 1.62), nose=(0, 18.7, 9.15, 1.0, .75, .7), tail=TAIL, parts=
  [["body",0,7.6,-2.2,5.4,7.6,5.6,0],["chest",0,10,1.2,4.5,5.6,3.8,0],["neck",0,14,.4,4,3.8,3.7,0],["head",0,20.8,1.2,7.1,6,6,0],["muzzle",0,17.9,6.9,2.35,1.8,2.5,0]]
  + both("haunch",4.6,3.8,-.6,3.2,3.8,4.8)+both("leg",2.5,5,4,1.35,5.4,1.45)+both("paw",2.6,.95,5,1.6,1,2.1)+both("paw",5.8,.9,3.6,1.6,1,2.6)+both("cheek",2.8,18.7,2.8,3.3,2.8,3.2)
  + both("ear",6.9,24.4,-.2,3.6,3,1.4,-36)+both("ear",8.7,26.8,-.2,2.5,3.6,1.05,-36)+both("ear",10.3,29.2,-.2,1.3,2.8,.75,-34),
  drape=both("ear",10.2,22.6,-.8,2.1,4.4,1.1,8)+both("ear",9.6,18.2,-.9,1.7,4.6,.95,4)+both("ear",11.9,20.2,-.9,1.1,4.6,.8,10),
  ear=(5.4, 22.3), blaze=(.28, 1.05, 19.5, 25.2), snout=(5.0, 19.7, 2.5, 19.0), bib=(4.0, 11.5, 16.6)),
 'real': dog.SHAPE}     # lifelike: plush proportions with real structure
white = dog.white
def lips(m, x, y, z):
    """0..1: how deep inside the fold between lip pads and chin a point is, plus the short cleft under the nose."""
    if 'mouth' not in m or z < 4.5: return 0
    y0, w = m['mouth']; a = abs(x); line = y0 - .05*math.sin(min(1, a/w)*math.pi) + 0.18*(a/w)**2; fade = max(0, 1-(a/w)**4)
    d = abs(y-line)/.30; c = a/.17 if y0 < y < m['nose'][1]-.5 else 9
    return max(0, 1-d)*fade if d < c else max(0, 1-c)*.8
def inside(parts, x, y, z):
    for n, a, b, c, rx, ry, rz, r in parts:
        t = math.radians(r); dx, dy = x-a, y-b; u, v = dx*math.cos(t)+dy*math.sin(t), -dx*math.sin(t)+dy*math.cos(t)
        if (u/rx)**2+(v/ry)**2+((z-c)/rz)**2 <= 1: return True
    return False
def limb(m, x, y, z, tail):
    """0 body 1 head 2/3 ears 4 tail 5/6 front legs 7/8 back legs"""
    a, s = abs(x), 1 if x < 0 else 0; ex, ey = m['ear']
    if tail: return 4
    if y > m['neck'][1] + .7:
        return 2+s if (a > ex and y > ey and y > ey - 2 + (ex + 2.6 - a)*1.1) or (a > ex + 1.6 and z < 1.4) else 1
    if a > ex + 2.2 and z < .6 and y > 11: return 2+s
    if .9 < a < 4.4 and z > 2.0 and y < 8.8: return 5+s
    if a > 2.8 and y < 6.6 and z > -6: return 7+s
    return 0
def blocks(name):
    """Surface blocks as [x,y,z,colour,limb,hidden-face mask]. Colours: 0 black 1 white 2 iris 3 nose 4 pupil 5 glint 6 ear hair"""
    m = MODELS[name]; G = {}; body = m['parts']+m['drape']
    for x in range(-17, 18):
        for y in range(0, 34):
            for z in range(-10, 12):
                t = inside(m['tail'], x, y+.5, z); b = inside(body, x, y+.5, z)
                if b or t: G[x, y, z] = limb(m, x, y+.5, z, t and not b)
    was = {}
    if name == 'real':   # her ears where they rest, not where the skin was modelled, so that a pose of zeros is Lebu resting
        from rig import ear_blocks
        was = ear_blocks(lambda x, y, z: limb(m, x, y, z, False) if inside(body, x, y, z) else 0)
        G = {k: l for k, l in G.items() if l not in (2, 3)}; was = {k: v for k, v in was.items() if k not in G}; G.update({k: v[0] for k, v in was.items()})
    N = [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)]; out = []; ex, ey, ez, er = m['eye']; nx, ny, nz = m['nose'][:3]; toy = name == 'toy'
    px = sorted({math.floor(ex), math.ceil(ex)}); py = [round(ey-1), round(ey-.0)-0]
    for (x, y, z), l in G.items():
        h = sum(1 << i for i, d in enumerate(N) if G.get((x+d[0], y+d[1], z+d[2])) == l)
        if h == 63: continue
        a = abs(x); k = 1 if l not in (2, 3) and white(m, x, y+.5, z, l == 4, .55) else 0; d = math.dist((a, y+.5, z), (ex, ey, ez))
        if l == 1 and z >= ez-1.9:
            if d < er + .53: k = 2
            if toy: k = 5 if k == 2 and a == (4 if x < 0 else 3) and y == 20 else 4 if k == 2 and a in (3, 4) and y in (19, 20) else k
            elif d < er + .53: k = 5 if a == (3 if x < 0 else 2) and y == 21 else 4
        if a <= (1 if toy else 0) and abs(y+.5-ny) < 1.05 and z >= nz-1.6: k = 3
        if l in (2, 3) and (was[x, y, z][1]-.5 if was else y) < m['ear'][1]: k = 6
        out.append([x, y, z, k, l, h])
    return out
if __name__ == '__main__':
    for n in MODELS: b = blocks(n); print(n, len(b), {k: sum(q[3] == k for q in b) for k in range(7)}, 'limbs', sorted({q[4] for q in b}))
