"""Frame times by phase, measured on the device by the app itself. phases.py [--sound] [SECONDS]: runs demo mode that long, then prints."""
import argparse, time
from contextlib import contextmanager
from rpc import call
FLOOR = {'pixel': 30, 'fur': 30, 'fur_tilt': 30, 'mood': 30}
# Absolute method 8 indices, including the unused M_NONE slot. Only phases with frames are sent.
MOVES = 'tilt earl earr sneeze treat glance paw spin lie flop rub curl shake'.split()
PHASES = ('pixel spill assemble blocks reveal fur fur_tilt stroke push to_blocks -'.split()
          + MOVES + 'come sniff lick look back skid peek dangle climb wet mood'.split())

@contextmanager
def sound_mode(sound):
    """Mute for the test. She stays mute: a test may end, or break off, with the demo still playing in the middle of the night."""
    if not sound and call(6, 'set sound 0') != 'ok':
        raise RuntimeError('Mute was not acknowledged')
    try:
        yield
    finally:
        if not sound: print('She is muted. Sound comes back at a restart, or with: python3 tools/rpc.py 6 "set sound 1"')

def table():
    out = []
    first = 0
    while page := call(8, str(first)):
        for line in page.splitlines():
            name, frames, mean, worst, slow, draw, tick, late = line.split()
            first = PHASES.index(name, first) + 1
            out.append((name, int(frames), 1e6/int(mean), int(worst)/1e3, int(slow),
                        int(draw)/1e3, int(tick)/1e3, int(late)))
    return out
def show(t):
    print(f"{'phase':10}{'frames':>8}{'fps':>7}{'floor':>7}{'worst ms':>10}{'>60 ms':>8}{'draw ms':>9}{'tick ms':>9}{'late':>6}")
    for n, k, f, w, s, d, ti, late in t: print(f"{n:10}{k:8}{f:7.1f}{FLOOR.get(n, 25):7}{w:10.1f}{s:8}{d:9.1f}{ti:9.1f}{late:6}  {'ok' if f >= FLOOR.get(n, 25) and not s else 'MISS'}")
if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('seconds', type=float, nargs='?', default=0)
    parser.add_argument('--sound', action='store_true', help='leave sound on')
    args = parser.parse_args()
    with sound_mode(args.sound):
        if args.seconds:
            if not call(7)['demo']: call(6, 'long')
            time.sleep(1.5); call(8, 'r'); call(1, 'r'); time.sleep(args.seconds)
        show(table()); v = call(1); print('free internal', v['free_internal'], 'psram', v['free_psram'], 'sound gaps', v['sound_gaps'], 'decoded', v['decoded'], 'mean ms', v['decode_us']/1e3, 'worst', v['decode_worst_us']/1e3, 'pages', v['pages'], 'near ready', v['near_ready'])
