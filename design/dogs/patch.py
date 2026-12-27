"""An invented dog: white with black patches and tan eyebrows, a soft coat of middling length, ears that fold over at the tips."""
import math
import numpy as np
NAME = 'Patch'
both, S = LEBU.both, LEBU.SHAPE
SHAPE = dict(S, parts=[p for p in S['parts'] if p[0] != 'ear']
    + both('ear', 6.2, 24.4, -.4, 3.0, 2.7, 1.2, -40) + both('ear', 7.9, 26.3, -.5, 2.3, 3.0, .95, -41) + both('ear', 9.4, 28.1, -.6, 1.4, 2.4, .7, -40),
    drape=[], blaze=(.5, 1.3, 19.5, 26.5), fur=dict(S['fur'], blaze=(.45, 1.25, 19.5, 26.5)))
EARS = {'earL': (4, 0, -34), 'earR': (4, 0, 34), 'tipL': (34, 0, -58), 'tipR': (34, 0, 58)}
SPOTS = ((-4.8, 9.5, .5, 2.5), (4.4, 4.8, 1.4, 2.6), (1.2, 12.2, -4.5, 3.0), (-3.4, 3.6, -4.0, 2.4))      # x, y, z, radius


def white(m, x, y, z, tail=False, thick=0):
    """True where she is white: everywhere but a mask over each eye, her ears, the root of her tail and a few spots."""
    if tail: return y > 9.0
    a = abs(x)
    if y > 15.9:
        if a > 5.0 and y > 21.5: return False                                               # ears
        mask = (a - 3.7) ** 2 / 9.0 + (y - 21.4) ** 2 / 13.0 + (z - 3.6) ** 2 / 36.0 < 1
        return not mask or a < max(.5, thick, 1.35 - (y - 19.5) * .10)
    return not any((x - sx) ** 2 + (y - sy) ** 2 + (z - sz) ** 2 < r * r for sx, sy, sz, r in SPOTS)


def paint(p, light, colour, part):
    """The third colour: tan, over each eye and on the cheeks, where the mask ends."""
    if part != 'body': return colour
    a = np.abs(p[:, 0]); x, y, z = a, p[:, 1], p[:, 2]
    tan = ((x - 2.5) ** 2 / .75 + (y - 23.3) ** 2 / .45 < 1) & (z > 3) | ((x - 4.9) ** 2 / 1.6 + (y - 18.8) ** 2 / 2.2 < 1) & (z > 1)
    out = colour.copy(); out[tan] = np.array([.30, .115, .035]) * np.exp(np.random.default_rng(5).normal(0, .22, (int(tan.sum()), 1))); return out


DARK, LIGHT = (.0115, .0095, .0090), (.84, .81, .76)
LENGTH = dict(body=.62, legs=.7, face=.8, ears=.7, fringe=.35, tail=.75)
FRINGE, FRINGE_PALE = .22, 2.
NECK = 48
IRIS = (.045, .020, .008)
ODD_LEGS = False
BLOCKS = [(40,37,42), (244,240,232), (128,66,30), (14,12,14), (8,6,9), (255,255,255), (34,30,34)]
LOOSE = [(244,240,232), (176,104,48), (84,80,92), (52,48,58)]
