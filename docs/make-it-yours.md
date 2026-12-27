# Make it yours

Seven changes, smallest first. Each was made and tried with the preview, and says what to change, where, and which tests will object.

1. [How it feels in the hand](#1-how-it-feels-in-the-hand): one number
2. [The colour of the blocks](#2-the-colour-of-the-blocks): two short lists
3. [The pixels](#3-the-pixels): a text file
4. [A sound](#4-a-sound): a WAV file
5. [What she does by herself](#5-what-she-does-by-herself): a table
6. [A new move](#6-a-new-move): a few lines of Python, and Blender
7. [Another animal](#7-another-animal)

For your own **dog**, go to [Your own dog](your-dog.md) instead: it does 2, 3 and 7 in one go.

After each change, `tools/preview.sh` shows you the result in about ten seconds, and `tools/test.sh` says what you broke. On the device, `tools/dev.sh code` installs new code, and `tools/dev.sh install` new code and artwork.

## 1. How it feels in the hand

[`firmware/components/lebu_core/include/motion_tuning.h`](../firmware/components/lebu_core/include/motion_tuning.h) has every number that decides how the device feels, each with what it does. The first:

```c
#define MOTION_FULL_TILT_DEG 35.f   /* tilt that counts as "all the way". Smaller = more sensitive */
```

Here the device is tipped by the same 14 degrees, at 35 and at 14:

![The same tilt twice. On the left she has turned a little. On the right she is turned as far as she goes, one ear up and the other folded.](pictures/yours-feel.webp)

`MOTION_SHAKE_REVERSALS`, at 3, is how many times your hand must turn round before she falls out of the LCD. At 2 she is easier to wake, and easier to wake by accident.

*Tests:* `test_motion` replays a real hand and holds these numbers to it. It failed for both changes above, which is its job. If yours feels better in your hand, change what it expects.

## 2. The colour of the blocks

Two places, because loose blocks are painted more brightly than the dog they make: hers are nearly black, and would be lost on a black screen.

| Which | Where | What |
|---|---|---|
| loose blocks | [`spill.c`](../firmware/components/lebu_core/src/spill.c), `spill_colour()` | four colours, for about 41, 12, 25 and 22 blocks in a hundred |
| the block dog | [`ragdoll.c`](../firmware/components/lebu_core/src/ragdoll.c), lines 5 and 6, `coat[]` | seven, in this order: dark fur, light fur, iris, nose, pupil, the glint in her eye, ear hair |

The numbers are red, green and blue, 0 to 255. To make her ginger:

| In | Change | To |
|---|---|---|
| `spill.c` | `{240, 232, 222}` `{150, 82, 40}` `{74, 70, 84}` `{44, 41, 52}` | `{255, 236, 206}` `{196, 88, 28}` `{232, 122, 46}` `{214, 100, 34}` |
| `ragdoll.c` | the first, `{38,35,44}`, and the last, `{50,38,40}` | `{232,122,46}` and `{196,88,28}` |

Then look at both, as `1-pixels.png` to `4-to-fur.png` in `build/colours`:

```bash
tools/preview.sh art/starter.pak build/colours < tools/films/your-dog.txt
```

![Ginger and white blocks spilling out, and the same colours on the block dog.](pictures/yours-colours.webp)

The blocks are lit from one side, so each colour shows lighter and darker than its numbers. The furry dog stays black and white: she is made of pictures. For those, see [your own dog](your-dog.md).

*Tests:* all 28 pass.

## 3. The pixels

[`design/sprite.txt`](../design/sprite.txt) is the dog in the LCD: 31 rows of 36, a dot for an empty cell and a hash for a dark one. Edit it in any text editor, then turn it into C:

```bash
python3 tools/sprite_c.py
```

Every dark cell becomes one loose block, 640 at the most. With the colours from step 2 and five minutes on a cat:

![A pixel cat in the LCD, ginger and white blocks spilling out, and Lebu in her own fur.](pictures/yours-pixels.webp)

She is still Lebu once her fur comes. That is step 7.

*Tests:* `test_lcd` compares the screen with a stored picture of Lebu, and `test_rattle` and `test_ragdoll` know where two of her pixels are. They fail for any other drawing.

## 4. A sound

The sounds are in [`firmware/sounds`](../firmware/sounds): 16 kHz, one channel, 16-bit WAV. Replace one and keep its name. `hop.wav` is the last block hopping home, `last.wav` the note as it lands. From anything you have:

```bash
ffmpeg -i mine.m4a -ar 16000 -ac 1 -c:a pcm_s16le firmware/sounds/hop.wav
```

The preview plays that folder straight away. To hear one sound without a film, write down when it happens:

```bash
echo '0.1 event hop 1' > events.txt
tools/hear.sh firmware/sounds events.txt one-hop.wav
```

On the device the sounds travel in the core pack, so put them in it:

```bash
python3 tools/repack.py build/lebu-core.pak build/mine.pak --drop snd/ --sounds firmware/sounds
LEBU_PAK=build/mine.pak tools/dev.sh install
```

Which sound plays when, and how loud, is in [`mixer.c`](../firmware/components/lebu_core/src/mixer.c). The beads and notes were made by [`tools/beads.py`](../tools/beads.py), which is a good place to start if you would rather make sounds than record them.

A tip from doing it wrong: for anything people know from life, a bark or a finger on glass, use a recording. For a toy's own noises, make them.

## 5. What she does by herself

Hold the AI button for two seconds and she goes through everything. The script is a table at the top of [`demo.c`](../firmware/components/lebu_core/src/demo.c): what the pretend hand does, for how long, and where.

```c
{RUB_OVER, 1.6f, LEBU_FREE, 150, 230, 190, 330, 4.f},   /* her cheek and side */
{TAP2, .5f, LEBU_FREE, 40, 300, 0, 0, 0},               /* add this: a treat, straight after */
```

To see it: `printf '0.2 long\n30 end\n' | tools/preview.sh build/lebu-full.pak build/demo`.

*Tests:* all pass with that line. `test_demo` and `test_glass` check that the demo still shows every move, and that one round of it is short enough to film.

## 6. A new move

You need [Blender](https://www.blender.org) (4.5 was used here) and about ten seconds of rendering a picture. A move is a function of time that turns bones, in [`design/rig.py`](../design/rig.py). This one dances:

```python
def dance(f):
    """Side to side, twice: her weight goes over, her head stays behind, and her tail keeps time."""
    k = float(key(f, (0, 0), (4, 1), (20, 1), (23, 0))); w = 2*math.pi*f/11.5; s, late = k*math.sin(w), k*math.sin(w-.9)
    p = {'pos': (1.3*s, .5*k*abs(math.sin(w)), 0), 'spine': (0, 0, -9*s), 'chest': (0, 8*s, -8*s), 'happy': .8*k, 'open': 1-.6*k,
         'earL': (0, 0, 14*late), 'earR': (0, 0, 14*late), 'tail0': (0, 0, -22*late), 'tail1': (0, 0, -14*late), 'tail2': (0, 0, -10*late)}
    look(p, (-3*k, 5*s, 15*late)); lift = 1.6*k
    plant(p, 'L', (0, lift*max(0, math.sin(w)), 0)); return plant(p, 'R', (0, lift*max(0, -math.sin(w)), 0))
```

`f` counts frames, 20 a second. The numbers are degrees and units of her body: she is about 32 high. It has to begin and end sitting still, so that anything can follow. Then:

1. **Name it** in `CLIPS`, further down in `rig.py`: `'dance': (24, dance, True)`. That is 24 frames, moving her whole body.
2. **Render it**: `python3 design/render_all.py build/dance dance --samples 44`. It took four minutes for 24 pictures on an Apple M-series laptop. `--samples 12` is enough to judge the movement. If Blender is not in your Applications folder, set `BLENDER` to where it is.
3. **Put it in a pack**: `python3 tools/repack.py art/starter.pak build/dance.pak --add build/dance`.
4. **Tell the app**: add `M_DANCE` before `M_COUNT` in [`lebu.h`](../firmware/components/lebu_core/include/lebu.h), and in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c) the line `[M_DANCE] = {"dance", 24, GP_SIT, GP_SIT, 0},` in `CLIP`, with `M_DANCE` in the check under it. The device's own table of names, `PH` in [`rpc.c`](../firmware/components/lebu_device/rpc.c), and `MOVES` in [`tools/phases.py`](../tools/phases.py) need the word `"dance"` after `"shake"`.
5. **Watch it**: `printf '0 state 3\n0.4 move 14\n2.4 end\n' | tools/preview.sh build/dance.pak build/dancing`.
6. **Give it a reason**: in `touched()` in `lebu.c`, the line for a gesture asks for a move. `l_ask(l, M_DANCE)`.

![Lebu dancing: her weight on one side, then the other, with her eyes half shut.](pictures/yours-dance.webp)

*Tests:* `test_glass` fails until the demo of step 5 shows the new move too.

A shorter way, with no C at all: render your frames under the name of a move that exists, `clip:paw:0` to `clip:paw:23`, and `--add` those.

## 7. Another animal

For a dog, the card in [`design/dogs`](../design/dogs) is all of it: [Your own dog](your-dog.md).

For anything else, start with the blocks. They need no Blender, and tell you in a minute whether the shape works. In a card, take away her long ear hair (`drape=[]`) and stand her ears up, and she is a cat:

![A ginger block cat whose fur comes in as Lebu, a black and white dog.](pictures/yours-cat.webp)

```python
# design/dogs/mycat.py
both, S = LEBU.both, LEBU.SHAPE
SHAPE = dict(S, drape=[], parts=[p for p in S['parts'] if p[0] != 'ear']
    + both('ear', 5.4, 25.2, -.2, 2.6, 3.0, 1.2, -14) + both('ear', 6.0, 27.6, -.3, 1.6, 3.0, .95, -14) + both('ear', 6.5, 29.8, -.4, .9, 2.2, .62, -14))
```

```bash
DOG=mycat python3 tools/repack.py art/starter.pak build/cat.pak --blocks
tools/preview.sh build/cat.pak
```

The fur stays Lebu's until you render your own. What a cat needs there, and a dog does not: a flat face, so `lips()`, the nose in [`dress.py`](../design/dress.py) and the lids; slit pupils; a tail that is thin and long, in the shape and in `weights()`; and other moves, because a cat does not lick a window like that. A rabbit's hind legs want a new skeleton. Expect days, not an evening.

The app itself does not care what it shows. A pack is a file of named pictures, blocks and hairs, and [`docs/contracts.md`](contracts.md) describes every one.

## If you want another app altogether

`lebu_core` never touches the hardware, and `lebu_device` knows little about dogs. Useful on their own: [`mosaico_video.c`](../firmware/shared/boards/esp-mosaico/mosaico_video.c) (no tearing, only what changed), [`motion.c`](../firmware/components/lebu_core/src/motion.c) (tilt, shakes, where the viewer is), [`cubedraw.c`](../firmware/components/lebu_core/src/cubedraw.c) (thousands of lit cubes), [`mixer.c`](../firmware/components/lebu_core/src/mixer.c), [`rpc.c`](../firmware/components/lebu_device/rpc.c) (measuring and replaying from a computer), and the [field guide](field-guide.md).
