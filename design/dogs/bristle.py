"""An invented dog: grey and wiry, with a beard, eyebrows and small pricked ears."""
import numpy as np
NAME = 'Bristle'
both, S = LEBU.both, LEBU.SHAPE
SHAPE = dict(S, parts=[p for p in S['parts'] if p[0] != 'ear']
    + both('ear', 5.9, 24.6, -.4, 2.7, 2.6, 1.2, -40) + both('ear', 7.3, 26.4, -.5, 1.8, 2.7, .95, -41) + both('ear', 8.5, 27.9, -.6, .95, 2.0, .62, -40),
    drape=[])
EARS = {'earL': (-3, 4, 12), 'earR': (-3, -4, -12), 'tipL': (16, 0, -18), 'tipR': (16, 0, 18)}


def white(m, x, y, z, tail=False, thick=0):
    """True where the coat is pale: beard, eyebrows, chest and feet."""
    if tail: return y > 15.0
    a = abs(x)
    if y > 15.9:
        if z > 4.2 and y < 19.3 and a < 3.4: return True                                    # beard and moustache
        return z > 3.0 and (a - 2.5) ** 2 / 2.4 + (y - 23.0) ** 2 / .75 < 1                  # eyebrows
    if y < 3.4 and z > 1: return True
    return 7.5 < y < 15.6 and z > .5 and a < 2.4


def grown(p, length, part):
    """The beard and the eyebrows are longer than the rest of her face."""
    if part != 'body': return length
    a, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    beard = (y > 15.9) & (y < 18.4) & (z > 4.4) & (a > .5); brow = (z > 3) & ((a - 2.5) ** 2 / 2.4 + (y - 23.0) ** 2 / .75 < 1)
    return length + 1.9 * beard + 1.3 * brow


DARK, LIGHT = (.060, .062, .070), (.56, .54, .50)
SKIN_DARK, SKIN_LIGHT = (.040, .040, .044), (.40, .34, .30)
VARIED = .85
LENGTH = dict(body=.60, legs=1.0, face=1.45, ears=.8, fringe=.2, tail=.55)
FRINGE, FRINGE_PALE, BROW_PALE = .15, 2., .3
CURL, STANDS = 2.4, 2.1
NECK = 48
LID, LID_LINE = (.035, .036, .040), (.30, .27, .25)
IRIS, NOSE = (.040, .018, .008), (.012, .011, .012)
ODD_LEGS = False
BLOCKS = [(104,106,114), (206,202,194), (128,66,30), (18,17,20), (8,6,9), (255,255,255), (84,86,94)]
LOOSE = [(214,210,202), (150,150,156), (116,118,128), (84,86,94)]
