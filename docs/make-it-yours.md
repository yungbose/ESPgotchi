# Make it yours

These seven changes start with the smallest. We made each one and checked it with the preview, and each section says what to change, where it is, and which tests will fail afterwards.

1. [How it feels in the hand](#1-how-it-feels-in-the-hand): one number
2. [The colour of the blocks](#2-the-colour-of-the-blocks): two short lists
3. [The pixels](#3-the-pixels): a text file
4. [A sound](#4-a-sound): a WAV file
5. [What she does by herself](#5-what-she-does-by-herself): a table
6. [A new move](#6-a-new-move): a few lines of Python, and Blender
7. [Another animal](#7-another-animal)

If you want your own dog, use [Your own dog](your-dog.md), which covers 2, 3 and 7 together.

After each change, `tools/preview.sh` shows you the result in about ten seconds, and `tools/test.sh` runs the tests. On the device, `tools/dev.sh code` installs new code, and `tools/dev.sh install` new code and artwork.

## 1. How it feels in the hand

[`firmware/components/lebu_core/include/motion_tuning.h`](../firmware/components/lebu_core/include/motion_tuning.h) holds the numbers that decide how the device feels, and a comment beside each says what it does. The first one is:

```c
#define MOTION_FULL_TILT_DEG 35.f   /* tilt that counts as "all the way". Smaller = more sensitive */
```

In both pictures the device is tipped by 14 degrees. The number is 35 on the left and 14 on the right:

![The same tilt twice. On the left she has turned a little. On the right she is turned as far as she goes, one ear up and the other folded.](pictures/yours-feel.webp)

`MOTION_SHAKE_REVERSALS` is how many times your hand must change direction before she falls out of the LCD. It is 3. With 2 she comes out more easily, sometimes when you did not mean it.

*Tests:* `test_motion` checks these numbers against a recorded hand, and it failed for both changes above. If your version feels better to you, change what the test expects.

## 2. The colour of the blocks

The colours are in two places. Lebu's fur is nearly black, so her loose blocks are painted brighter than the block dog, or you would not see them on the black screen.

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

The blocks are lit from one side, so each colour shows lighter and darker than its numbers. The furry dog stays black and white, because she is made of rendered pictures. To change those, see [your own dog](your-dog.md).

*Tests:* all 28 pass.

## 3. The pixels

[`design/sprite.txt`](../design/sprite.txt) is the dog in the LCD: 31 rows of 36, a dot for an empty cell and a hash for a dark one. Edit it in any text editor, then turn it into C:

```bash
python3 tools/sprite_c.py
```

Each dark cell becomes one loose block, and there is room for 640. This is a cat, with the colours from step 2:

![A pixel cat in the LCD, ginger and white blocks spilling out, and Lebu in her own fur.](pictures/yours-pixels.webp)

Once the fur comes she is still Lebu, which step 7 deals with.

*Tests:* `test_lcd` compares the screen with a stored picture of Lebu, and `test_rattle` and `test_ragdoll` rely on the position of some of her pixels, so all three fail for another drawing.

## 4. A sound

The sounds are in [`firmware/sounds`](../firmware/sounds) as 16-bit WAV files with one channel at 16 kHz. You can replace any of them if you keep its name. `hop.wav` is the last block hopping home, and `last.wav` is the note as it lands. This converts a recording of yours:

```bash
ffmpeg -i mine.m4a -ar 16000 -ac 1 -c:a pcm_s16le firmware/sounds/hop.wav
```

The preview plays the sounds from that folder. To hear one without making a film, write down when it happens:

```bash
echo '0.1 event hop 1' > events.txt
tools/hear.sh firmware/sounds events.txt one-hop.wav
```

On the device the sounds are part of the core pack, so put yours into it:

```bash
python3 tools/repack.py build/lebu-core.pak build/mine.pak --drop snd/ --sounds firmware/sounds
LEBU_PAK=build/mine.pak tools/dev.sh install
```

Which sound plays when, and how loud, is in [`mixer.c`](../firmware/components/lebu_core/src/mixer.c). The beads and notes were made by [`tools/beads.py`](../tools/beads.py), which is a good place to start if you would rather make sounds than record them.

We found that sounds people know from life, such as a bark or a finger on glass, need a recording. Synthetic ones worked for the toy's own noises.

## 5. What she does by herself

If you hold the AI button for two seconds, she goes through her tricks by herself. The script is a table at the top of [`demo.c`](../firmware/components/lebu_core/src/demo.c): each line says what a pretend hand does, for how long, and where.

```c
{RUB_OVER, 1.6f, LEBU_FREE, 150, 230, 190, 330, 4.f},   /* her cheek and side */
{TAP2, .5f, LEBU_FREE, 40, 300, 0, 0, 0},               /* add this: a treat, straight after */
```

To see it: `printf '0.2 long\n30 end\n' | tools/preview.sh build/lebu-full.pak build/demo`.

*Tests:* all pass with that line. `test_demo` and `test_glass` check that the demo still shows every move, and that one round of it is short enough to film.

## 6. A new move

You need [Blender](https://www.blender.org) (we used 4.5), and about ten seconds of rendering for each picture. A move is a Python function in [`design/rig.py`](../design/rig.py) that turns her bones as time passes. This one makes her dance:

```python
def dance(f):
    """Side to side, twice: her weight goes over, her head stays behind, and her tail keeps time."""
    k = float(key(f, (0, 0), (4, 1), (20, 1), (23, 0))); w = 2*math.pi*f/11.5; s, late = k*math.sin(w), k*math.sin(w-.9)
    p = {'pos': (1.3*s, .5*k*abs(math.sin(w)), 0), 'spine': (0, 0, -9*s), 'chest': (0, 8*s, -8*s), 'happy': .8*k, 'open': 1-.6*k,
         'earL': (0, 0, 14*late), 'earR': (0, 0, 14*late), 'tail0': (0, 0, -22*late), 'tail1': (0, 0, -14*late), 'tail2': (0, 0, -10*late)}
    look(p, (-3*k, 5*s, 15*late)); lift = 1.6*k
    plant(p, 'L', (0, lift*max(0, math.sin(w)), 0)); return plant(p, 'R', (0, lift*max(0, -math.sin(w)), 0))
```

`f` counts frames, 20 a second. The numbers are degrees, and units in which she is about 32 high. A move has to begin and end with her sitting still, so that another can follow. Then:

1. **Name it** in `CLIPS`, further down in `rig.py`: `'dance': (24, dance, True)`. That is 24 frames, moving her whole body.
2. **Render it**: `python3 design/render_all.py build/dance dance --samples 44`. It took four minutes for 24 pictures on an Apple M-series laptop. `--samples 12` is enough to judge the movement. If Blender is not in your Applications folder, set `BLENDER` to where it is.
3. **Put it in a pack**: `python3 tools/repack.py art/starter.pak build/dance.pak --add build/dance`.
4. **Tell the app**: add `M_DANCE` before `M_COUNT` in [`lebu.h`](../firmware/components/lebu_core/include/lebu.h), and in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c) the line `[M_DANCE] = {"dance", 24, GP_SIT, GP_SIT, 0},` in `CLIP`, with `M_DANCE` in the check under it. The device's own table of names, `PH` in [`rpc.c`](../firmware/components/lebu_device/rpc.c), and `MOVES` in [`tools/phases.py`](../tools/phases.py) need the word `"dance"` after `"shake"`.
5. **Watch it**: `printf '0 state 3\n0.4 move 14\n2.4 end\n' | tools/preview.sh build/dance.pak build/dancing`.
6. **Give it a reason**: in `touched()` in `lebu.c`, find the line for the gesture you want and make it call `l_ask(l, M_DANCE)`.

![Lebu dancing: her weight on one side, then the other, with her eyes half shut.](pictures/yours-dance.webp)

*Tests:* `test_glass` fails until the demo of step 5 shows the new move too.

You can avoid the C by replacing a move that exists. Render your frames under its name, `clip:paw:0` to `clip:paw:23`, and `--add` those.

## 7. Another animal

For another dog, follow [Your own dog](your-dog.md).

For any other animal, start with the blocks, because you can see them without Blender. If you write a card that removes Lebu's long ear hair (`drape=[]`) and stands her ears up, you get a cat:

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

The fur stays Lebu's until you render your own, and a furry cat needs changes to the scripts as well as a card. Its flat face means new numbers in `lips()`, in the nose in [`dress.py`](../design/dress.py) and in the eyelids. It also needs slit pupils, a long thin tail (in the shape and in `weights()`), and some moves of its own. A rabbit would need a different skeleton for its hind legs. Plan on several days.

You would not have to change the app for this. It plays whatever pictures, blocks and hairs it finds in the pack, and [`docs/contracts.md`](contracts.md) describes the format.

## Parts for another app

These files are useful without the dog: [`mosaico_video.c`](../firmware/shared/boards/esp-mosaico/mosaico_video.c) (no tearing, only what changed), [`motion.c`](../firmware/components/lebu_core/src/motion.c) (tilt, shakes, where the viewer is), [`cubedraw.c`](../firmware/components/lebu_core/src/cubedraw.c) (thousands of lit cubes), [`mixer.c`](../firmware/components/lebu_core/src/mixer.c), [`rpc.c`](../firmware/components/lebu_device/rpc.c) (measuring and replaying from a computer), and the [field guide](field-guide.md).
