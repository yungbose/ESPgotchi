"""Runs Lebu on the device with recorded motion and touches, measures every state against its floor and takes screenshots.
One program at a time may talk to the device. device_check.py [--sound] OUT_DIR [hero|moves|glass|demo MINUTES]"""
import argparse, csv, json, math, os, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rpc import P, call, raw
from phases import MOVES, table, sound_mode
REC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'firmware', 'tests', 'recordings')
STATES = ['pixel', 'spill', 'blocks', 'free']
def send(method, fmt, rows, body=900, play=True):
    """Uploads samples in pieces, then plays them. Uploading takes a moment: load() first when timing matters."""
    size = struct.calcsize(fmt); per = (body-1)//size; first = 1
    for i in range(0, len(rows), per): call(method, hexed=(bytes([first]) + b''.join(struct.pack(fmt, *r) for r in rows[i:i+per])).hex()); first = 0
    if play: call(method, hexed='02')
def play(method=4): call(method, hexed='02')
def shake(name='shake', seconds=1.4, play=True):
    """Just the shake out of a recording, so she is then left to settle."""
    rows = [[float(v) for v in r.values()] for r in csv.DictReader(open(f'{REC}/{name}.csv'))]
    send(4, '<6h', [[round(v*1000) for v in r[1:4]]+[round(v*10) for v in r[4:7]] for r in rows if r[0] <= seconds], play=play)
def motion(name):
    rows = [[float(v) for v in r.values()] for r in csv.DictReader(open(f'{REC}/{name}.csv'))]
    send(4, '<6h', [[round(v*1000) for v in r[1:4]]+[round(v*10) for v in r[4:7]] for r in rows])
def path(points, hz=100):
    """points: (seconds, x, y); the finger moves evenly between them, then lifts."""
    out = []
    for (t0, x0, y0), (t1, x1, y1) in zip(points, points[1:]):
        n = max(1, round((t1-t0)*hz)); out += [(round((t0+(t1-t0)*i/n)*1000), round(x0+(x1-x0)*i/n), round(y0+(y1-y0)*i/n)) for i in range(n)]
    t = points[-1]; out += [(round(t[0]*1000), round(t[1]), round(t[2])), (round(t[0]*1000)+10, -1, -1)]
    send(5, '<3h', out)
def do(c): return call(6, c)
def phases_reset(): return call(8, 'r')
def info(): return call(7)
def stats(reset=False): return call(1, 'r' if reset else '')
def shot(f):
    if os.path.exists(f): os.remove(f)
    out, err = raw('screenshot', f)
    if not os.path.exists(f): print('no screenshot:', out[-300:], err[-300:])
def wait(test, seconds):
    end = time.time()+seconds
    while time.time() < end:
        i = info()
        if test(i): return i
        time.sleep(.1)
    raise SystemExit(f'gave up waiting; she is {i}')
def measure(name, floor, seconds, results):
    stats(True); time.sleep(seconds); v = stats()
    i = info(); v['us'], v['layer'] = i['us'], i['layer']; ok = v['fps'] >= floor and v['max_ms'] <= 60
    results.append(dict(name=name, floor=floor, ok=ok, **v)); print(f"{'ok  ' if ok else 'MISS'} {name:16} {v['fps']:5.1f} fps (floor {floor})  p95 {v['p95_ms']} ms  worst {v['max_ms']} ms  tick/prep/top/bottom/split {v['us']}  layers {v['layer']}", flush=True)
def end_demo():
    if info()['demo']: do('short'); time.sleep(.3)    # a shake or a touch would only end it
def by_phase(names, floor, r):
    for n, k, f, w, s, d, ti, late in table():
        if n in names:
            r.append(dict(name=n, floor=floor, ok=f >= floor and not s, fps=f, max_ms=w, frames=k, late=late)); print(f"{'ok  ' if r[-1]['ok'] else 'MISS'} {n:16} {f:5.1f} fps (floor {floor})  worst {w} ms  frames {k}  late pictures {late}", flush=True)
def hero(out):
    r = []
    do('state 0'); do('light'); time.sleep(1)
    measure('pixel at rest', 30, 4, r); motion('tilt_circle'); time.sleep(.3); measure('pixel tilting', 30, 3, r); shot(out+'/pixel.png'); time.sleep(1.5)
    # The opening moves on faster than a remote call answers, so the device sorts these frame times by stage itself.
    phases_reset(); shake(); wait(lambda i: i['state'] == 3 and i['reveal'] >= 1, 20)
    by_phase(['spill', 'assemble', 'blocks', 'reveal'], 25, r)
    wait(lambda i: i['reveal'] >= 1, 4); time.sleep(.5); measure('fur at rest', 30, 3, r); shot(out+'/free.png')
    motion('tilt_circle'); time.sleep(.3); measure('fur tilting', 30, 3, r); time.sleep(2)
    path([(0, 190, 170), (.5, 290, 190), (1, 200, 180), (1.5, 285, 220), (2, 190, 250), (2.5, 240, 330), (3, 215, 380), (3.5, 285, 200)]); time.sleep(.3); measure('stroking', 25, 2.8, r); time.sleep(1.2)
    path([(0, 240, 330), (1.9, 240, 330)]); time.sleep(.25); measure('push', 25, 1.0, r); wait(lambda i: i['state'] == 0, 5); shot(out+'/back.png')
    time.sleep(1); shake(); wait(lambda i: i['state'] == 1 and i['t'] > 1.7, 9); shot(out+'/pour.png')    # a screenshot slows her down, so it gets its own shake
    return r
def moves(out):
    """Most moves are over before a second remote call is answered, so the device times each one itself. Screenshots come after."""
    r = []; do('state 3'); time.sleep(1)
    def up(): wait(lambda i: i['place'] == 1 and i['move'] == 0, 14)
    def one(n, name, picture):
        do(f'move {n}')
        if picture and name in ('paw', 'spin', 'lie', 'flop', 'curl'): shot(f'{out}/{name}.png')
        time.sleep(1.9)
        if name == 'flop': path([(0, 200, 380), (.6, 290, 390), (1.2, 200, 385), (1.8, 290, 380)]); time.sleep(.3); picture and shot(out+'/rub.png')
        if name == 'curl': picture and shot(out+'/asleep.png'); do('voice')
        if name == 'lie': picture and shot(out+'/lying.png'); path([(0, 36, 340), (.3, 36, 200)])
        up()
    phases_reset()
    for n, name in enumerate(MOVES, 1):
        if name != 'rub': one(n, name, False)
    by_phase(MOVES, 25, r)
    for n, name in enumerate(MOVES, 1):
        if name in ('paw', 'spin', 'lie', 'flop', 'curl'): one(n, name, True)
    return r
def roll(points, hz=100, play=True):
    """The device turned in the hand: points are (seconds, degrees), positive when things fall to the right of the screen."""
    rows = []
    for (t0, a0), (t1, a1) in zip(points, points[1:]):
        n = max(1, round((t1-t0)*hz))
        for i in range(n):
            a = math.radians(a0+(a1-a0)*i/n); rows.append((round(-math.sin(a)*1000), round(math.cos(a)*1000), 0, 0, 0, round(-(a1-a0)/(t1-t0)*10)))
    send(4, '<6h', rows, play=play)
def glass(out):
    """Every new moment, timed by the device itself; then pictures, which slow her down."""
    r = []; do('state 3'); time.sleep(12)       # the shelf fills
    def sitting(seconds=25): return wait(lambda i: i['scene'] == 0 and i['move'] == 0 and i['place'] == 1 and i['reveal'] >= 1, seconds)
    def visit(): do('visit'); wait(lambda i: i['scene'] == 1, 12)
    phases_reset(); visit(); sitting(); time.sleep(3)
    by_phase(['come', 'sniff', 'lick', 'look', 'back', 'wet'], 25, r)
    for again in range(2):
        roll([(0, 0), (.5, 0), (1, 75), (3.5, 75), (4.1, 180), (8, 180), (8.7, 0), (12, 0)], play=False); phases_reset(); play(); time.sleep(11); sitting()
        by_phase(['skid', 'peek', 'dangle', 'climb', 'shake'], 25, r)
    print('near pictures ready', stats().get('near_ready'), 'pages', stats().get('pages'))
    visit(); wait(lambda i: i['clip'] >= 2, 6); shot(out+'/lick.png'); sitting()
    roll([(0, 0), (.6, 180), (12, 180), (12.7, 0), (14, 0)]); time.sleep(3.5); shot(out+'/dangle.png'); time.sleep(9); sitting()
    return r
def demo(out, minutes):
    boot = json.loads(raw('device-status')[0])['device']['boot_id_text']
    phases_reset()
    do('long'); seen = set(); t0 = time.time(); rows = []; next_ = 0; stops = []
    while time.time()-t0 < minutes*60:
        i = info(); seen.add((STATES[i['state']], i['move']))
        if not i['demo'] and time.time()-t0 > 3:       # picked up, tapped or shaken: that ends it, and hanging about proves nothing
            stops.append(round(time.time()-t0)); print('the demo was stopped at', stops[-1], 's, started again', flush=True); do('long'); time.sleep(1)
        if time.time() >= next_:
            v = stats(True); next_ = time.time()+20; rows.append([round(time.time()-t0), v['fps'], v['p95_ms'], v['max_ms'], v['free_internal'], v['free_psram']]); print(*rows[-1], flush=True)
        time.sleep(.4)
    now = json.loads(raw('device-status')[0])['device']
    print('same boot:', now['boot_id_text'] == boot, 'crashes:', now['crash_count'], 'demo stopped at:', stops, 'seen:', sorted(seen))
    return dict(rows=rows, same_boot=now['boot_id_text'] == boot, crashes=now['crash_count'], stops=stops, seen=sorted(seen), phases=table())
if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out')
    parser.add_argument('mode', nargs='?', default='hero', choices=['hero', 'moves', 'glass', 'demo'])
    parser.add_argument('minutes', nargs='?', type=float)
    parser.add_argument('--sound', action='store_true', help='leave sound on')
    args = parser.parse_args()
    if args.mode == 'demo' and args.minutes is None:
        parser.error('demo needs a duration in minutes')
    out, what = args.out, args.mode
    os.makedirs(out, exist_ok=True)
    with sound_mode(args.sound):
        end_demo()
        r = demo(out, args.minutes) if what == 'demo' else {'hero': hero, 'moves': moves, 'glass': glass}[what](out)
        end_demo()
    with open(f'{out}/{what}.json', 'w') as f:
        json.dump(r, f, indent=1)
