"""An invented dog: caramel, a smooth coat, big ears that hang, a white blaze and socks."""
NAME = 'Caramel'
both, S = LEBU.both, LEBU.SHAPE
SHAPE = dict(S, parts=[p for p in S['parts'] if p[0] not in ('ear', 'cheek')]
    + both('cheek', 2.7, 19.3, 2.3, 3.0, 2.8, 3.0)
    + both('ear', 6.3, 24.4, -.4, 3.3, 3.0, 1.2, -40) + both('ear', 8.3, 26.6, -.5, 2.9, 3.4, 1.0, -41) + both('ear', 10.0, 28.6, -.6, 2.3, 2.7, .8, -40),
    drape=[])
EARS = {'earL': (8, 0, -112), 'earR': (8, 0, 112), 'tipL': (0, 0, -16), 'tipR': (0, 0, 16)}


def white(m, x, y, z, tail=False, thick=0):
    a = abs(x)
    if tail: return y > 15.2
    if y > 15.9:                                    # her head: a blaze that widens over the muzzle
        if z > 5.2 and y < 18.4 and a < 2.0: return True
        return z > 1.6 and y < 25.0 and a < max(.35, thick, 1.0 - (y - 19.0) * .11)
    if y < 2.4 and z > 1: return True               # four socks
    return 6.0 < y < 15.4 and z > .4 and a < 2.0    # and a narrow bib


DARK, LIGHT = (.300, .125, .040), (.84, .78, .68)
SKIN_DARK, SKIN_EAR = (.200, .090, .040), (.36, .19, .13)
VARIED = .22
LENGTH = dict(body=.34, legs=.5, face=.75, ears=.5, fringe=.12, tail=.42)
FRINGE, FRINGE_PALE, BROW_PALE = .05, 1.6, .25
CURL = .5
NECK = 48
LID, LID_LINE = (.20, .085, .035), (.035, .015, .010)
IRIS, NOSE = (.055, .022, .008), (.030, .018, .015)
ODD_LEGS = False
BLOCKS = [(196,126,62), (244,234,214), (128,66,30), (44,26,20), (24,14,10), (255,255,255), (150,84,38)]
LOOSE = [(244,234,214), (150,82,40), (206,134,66), (178,108,50)]
