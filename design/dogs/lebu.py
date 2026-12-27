"""Lebu's card: everything that makes this dog look like herself, in one place. docs/your-dog.md explains how to write another.

Copy this file to dogs/NAME.py, change the numbers, and put DOG=NAME in front of any command that uses design/.
Units: her sitting height is about 32. x to her own left (the right of the picture), y up from the floor, z to the viewer.
A shape is an ellipsoid: [group, x, y, z, half width, half height, half depth, turned by degrees]. both() makes the pair.
Colours of fur and skin are linear light, 0 to 1: .01 is black, .08 a warm brown, .30 a light caramel, .80 white."""
import math

NAME = 'Lebu'


def both(n, x, y, z, a, b, c, r=0):
    return [[n, x, y, z, a, b, c, r], [n, -x, y, z, a, b, c, -r]]


# ---------- shape: body, head, muzzle, ears, legs, tail ----------
# eye: centre and radius. nose: centre and half sizes. mouth: height and half width of the lip line. ear: where the ears begin.
# blaze, snout and bib are the measurements white() uses below. drape: long ear hair, for the block model only.
SHAPE = dict(neck=(0, 15.0, .2), eye=(3.45, 20.45, 5.05, 1.62), nose=(0, 18.85, 8.12, 1.08, .8, .66),
  mouth=(17.0, 1.6), tail=[["tail",6.2,4.2,-5,1.4,2.3,1.4,-42],["tail",9.0,7.2,-5.4,1.4,2.9,1.4,-26],["tail",10.2,11.2,-5.3,1.4,2.8,1.35,4],["tail",9.5,14.8,-5,1.15,2.3,1.15,26]], parts=
  [["body",0,7.6,-2.3,5.3,7.5,5.5,0],["chest",0,10.4,1.0,4.6,5.7,3.9,0],["neck",0,14.8,.3,4.0,3.9,3.6,0],["head",0,21.4,.6,6.55,5.45,5.6,0],["bridge",0,19.9,5.0,1.7,1.35,2.0,0],["muzzle",0,18.4,5.6,2.3,1.75,2.4,0],["chin",0,16.72,5.1,1.2,.45,1.4,0]]
  + both("pad",0.99,17.95,6.95,1.22,1.2,1.35)+both("shoulder",3.4,9.8,1.3,2.0,3.6,2.4)+both("haunch",4.5,3.8,-.8,3.0,3.8,4.7)+both("leg",2.5,5.2,3.8,1.3,5.4,1.4)+both("paw",2.6,.95,4.9,1.5,.95,1.9)+both("paw",5.5,.9,3.3,1.5,.95,2.5)
  + both("toe",2.6,.75,6.75,.62,.68,.6)+both("toe",1.65,.72,6.3,.55,.62,.6)+both("toe",3.55,.72,6.3,.55,.62,.6)+both("toe",5.5,.7,5.75,.62,.65,.6)+both("toe",6.45,.68,5.2,.55,.6,.6)
  + both("cheek",2.9,19.45,2.3,3.15,2.85,3.0)+both("brow",2.7,22.6,3.9,1.9,1.3,1.4)
  + both("ear",6.4,24.5,-.4,3.3,2.8,1.2,-40)+both("ear",8.3,26.7,-.5,2.3,3.3,.95,-41)+both("ear",10.0,28.8,-.6,1.15,2.7,.62,-40),
  drape=both("ear",9.6,22.9,-1,2.0,4.2,1.0,14)+both("ear",8.9,19.0,-1,1.6,4.3,.9,8)+both("ear",11.5,21.2,-1,1.05,4.0,.75,18),
  ear=(5.1, 22.7), blaze=(.24, .95, 19.9, 25.3), snout=(4.8, 19.7, 2.2, 18.6), bib=(2.5, 11.2, 17.0),
  # finer shapes for the furry version only; the blocks are too coarse to show them. Her left limbs, mirrored for the right
  fur=dict(nose=1.05, blaze=(.13, .62, 20.0, 25.7), arm=[["leg",2.5,5.4,3.75,1.22,5.3,1.3,0],["paw",2.6,.98,4.7,1.38,.9,1.7,0],["toe",2.2,.74,6.35,.46,.66,.86,0],["toe",3.02,.74,6.35,.46,.66,.86,0],["toe",1.52,.68,5.75,.42,.6,.84,0],["toe",3.7,.68,5.75,.42,.6,.84,0]],
   hip=[["haunch",4.5,3.8,-.8,3.0,3.8,4.7,0],["paw",5.5,.95,2.9,1.38,.88,2.3,0],["toe",5.12,.72,5.3,.46,.64,.84,0],["toe",5.94,.72,5.3,.46,.64,.84,0],["toe",4.45,.66,4.75,.42,.58,.82,0],["toe",6.6,.66,4.75,.42,.58,.82,0]]))


# ---------- markings: where the light fur is ----------
def white(m, x, y, z, tail=False, thick=0):
    """thick widens the forehead stripe so one-unit blocks can show it."""
    a = abs(x)
    if tail: return y > 13.2 - (1.0 if m is SHAPE else 0)
    mn, top, y0, y1 = m['blaze']; sz, sy, sw, sr = m['snout']; bw, bt, by = m['bib']; ny = m['neck'][1]
    if y > ny + .9 and not (y < by and z < sz - 1.4):
        if y < 16.95 and z > .5: return True      # the thin white edge of her jaw
        if z > sz and y < sy and a < sw + (sr - y)*.35: return True
        return z > 1.6 and y < y1 and abs(x + .05*(y - 20) + .20*math.sin(y*1.55 + .6)*min(1, max(0, (y - 19.6)*.6))) < max(mn, thick, top - (y - y0)*.14)
    if y < 2.2 and z > 1: return not (-4.4 < x < -.9 and z < 5.5)   # her right front leg is black down to its toes
    if .9 < x < 4.3 and z > 2.2 and y < 5.6: return True            # her left one is white from the elbow down
    if 6.8 < y <= by and z > -.1 and a < bw - max(0, bt - y)*.42: return True
    return by - 3.8 < y < by - .2 and a < bw + .6 and z > -1


# ---------- coat ----------
DARK, LIGHT = (.0098, .0080, .0076), (.82, .78, .72)            # the two colours white() chooses between
SKIN_DARK, SKIN_LIGHT, SKIN_EAR = (.016, .013, .012), (.72, .56, .49), (.075, .042, .036)
VARIED = .30            # how much one dark hair differs from the next. A grey, grizzled coat: .7
LENGTH = dict(body=1., legs=1., face=1., ears=1., fringe=1., tail=1.)     # times Lebu's: she is long-haired. Smooth: .35
FRINGE = 1.             # how much long hair hangs from the ears. A smooth ear: .04
FRINGE_PALE = 5.5       # one hair in five of it is this many times paler
BROW_PALE = 1.6         # the coat beside the bridge of the nose, this much paler again
CURL = 1.               # how far a lock waves. A wire coat: 2
STANDS = 1.             # how far the hair stands off the skin. A wire coat: 2
NECK = 0                # head moves are drawn over the still body. If a short coat shows a seam at the neck, take in this many more pixels: 48


def paint(p, light, colour, part):
    """A last word on the colour of every hair: p its root, light what white() said, colour what it has got. For a third colour."""
    return colour


def grown(p, length, part):
    """A last word on how long each hair is, in units, from its root p. For a beard, or feathered legs."""
    return length


# ---------- ears at rest, eyes, nose ----------
# degrees about x, y, z, added to the shape above, which stands up. Ears that hang: about -100 for L and 100 for R, on z.
EARS = {'earL': (-3, 4, -6), 'earR': (-3, -4, 6), 'tipL': (0, 0, -2), 'tipR': (0, 0, 2)}
IRIS, NOSE = (.018, .0075, .004), (.022, .020, .020)
LID, LID_LINE = (.014, .011, .010), (.36, .265, .23)     # the eyelids' skin, and the line where they meet: it has to show against the coat
# Lebu's front legs do not match: her right one is black down to white toes. Two small corrections in dress.py are only for that.
ODD_LEGS = True

# ---------- the same dog as blocks, for tools/dog_c.py: these are screen colours, 0 to 255 ----------
BLOCKS = [(38,35,44), (240,232,222), (128,66,30), (12,10,14), (8,6,9), (255,255,255), (50,38,40)]     # dark, light, iris, nose, pupil, glint, ear hair
LOOSE = [(240,232,222), (150,82,40), (74,70,84), (44,41,52)]    # knocked loose, on black: brighter than her coat, or she would be lost
