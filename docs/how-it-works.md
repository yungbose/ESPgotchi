# How it works

Eight ideas, each useful without the dog. The chip has two cores at 320 MHz, 32 MB of memory and no 3D graphics hardware. Every number here is from [measurements.md](measurements.md) unless it says otherwise, taken on the device.

1. [Two dogs, one model, one camera](#1-two-dogs-one-model-one-camera)
2. [Draw rows, not objects](#2-draw-rows-not-objects)
3. [Decode what can still be in time](#3-decode-what-can-still-be-in-time)
4. [Only the hair under your finger is alive](#4-only-the-hair-under-your-finger-is-alive)
5. [Liquid that bends the picture](#5-liquid-that-bends-the-picture)
6. [A tilt turns, a shake pushes](#6-a-tilt-turns-a-shake-pushes)
7. [Many small sounds](#7-many-small-sounds)
8. [A real hand, replayed on a desktop](#8-a-real-hand-replayed-on-a-desktop)

The whole of it, once round:

<img src="pictures/one-shake.svg" width="560" alt="A shake travels from the motion sensor, to a test that tells a shake from a tilt, to 524 loose blocks; then to the screen, drawn in 13.5 milliseconds on two cores, and to the speaker, as beads and notes.">

## 1. Two dogs, one model, one camera

<img src="pictures/fur.webp" width="400" alt="Blocks lift off a block dog from the nose outwards, and the same dog in fur is underneath in exactly the same place.">

The change from blocks to fur has nothing to line up, because it cannot be out of line. The dog is about seventy ellipsoids on [a card](../design/dogs/lebu.py). Blender melts them into a skin and grows 194,000 hairs on it. The same ellipsoids, filled with cubes, are the block dog: 1,496 of them. Both are seen through one camera, down to the focal length, in [`design/lebu.py`](../design/lebu.py) and [`vec.h`](../firmware/components/lebu_core/include/vec.h).

They share one skeleton too. Every rendered picture carries 30 numbers, the pose of nine limbs, worked out so that the blocks stand as the fur does. So she can fall apart from the middle of any move.

*Steal this:* if two ways of drawing a thing have to meet, make both from one source, and there is no seam to hide.

## 2. Draw rows, not objects

Every drawing function takes a band, from row `y0` to row `y1`, and only reads what the tick prepared. The device calls it twice at once, with the top of the screen on one core and the bottom on the other. After every frame the border moves a little towards whoever was slower. Nothing is locked, because nothing is shared.

Two cores are not twice one: 1,489 cubes went from 14.3 ms to 11.9. Memory is the limit. What helped more was drawing each layer 24 rows at a time, so that the rows stay in the cache, and working out in advance which pixels her solid body will cover, and never drawing those.

Then send only the part that changed. A whole frame takes 23 to 34 ms, and the panel makes that two refreshes: 29.7 frames a second at best. The LCD alone goes at 59.6.

*Where:* `lebu_draw()` in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c).

## 3. Decode what can still be in time

Her fur is 1,334 rendered pictures, in 28 MB. Each is two JPEGs, one for colour and one for transparency, that the chip decodes in 7.8 ms on average. That is quick enough only if you ask for the right one.

Ours asked for the picture due now. It was ready one frame later, when the next was due, and never shown. For two installs, `look` had 120 late pictures out of 120, at a perfect 29.7 frames a second. The cure is three rules:

- ask for what can still arrive in time, the nearest first
- when it is late, show the newest that is ready, not the old one
- under a finger, ask where the springs will have carried her in the next eighth of a second, not where she is

The first two took it from 120 of 120 to 15 of 116. The third took stroking from 65 late pictures to 1.

*Where:* `prefetch()` and `fetch_frame()` in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c), and [`sprites.c`](../firmware/components/lebu_core/src/sprites.c).

## 4. Only the hair under your finger is alive

<img src="pictures/stroke.webp" width="400" alt="A finger strokes the dog. Fur parts under it, and she leans in.">

A real coat is far beyond this chip. But a coat only has to move where it is touched. About 4,000 hairs were cut out of the finished render, each with its true place in space, which way the skin faces, and the colour it had there. A finger wakes the hairs under it. Each is a damped spring that is drawn over the picture while it moves, and goes back to being part of the picture when it stops.

The light on a hair depends on which way it lies, so brushing changes the sheen.

The one slow frame in a long stroke came from here: 3,591 hairs awake cost 8 ms a step, and a late frame ran two steps, which made the next one late as well. Now they move once a frame, on both cores.

*Where:* [`hair.c`](../firmware/components/lebu_core/src/hair.c).

## 5. Liquid that bends the picture

<img src="pictures/lick.webp" width="400" alt="She licks the glass from the inside. Slime runs down it, bending the picture behind, and a finger wipes it.">

The slime is a height for every three pixels, 160 by 160 of them. Her tongue raises it, gravity pulls it, a finger scrapes it away. To draw it, look at the slope at each pixel: it says how far to shift the picture behind, and how much light to catch. The red, green and blue in the drops are the sub-pixels of a screen, seen through a drop of water.

It is drawn over the finished frame, in place, so a row must not be bent before a neighbour has looked at it. A ring of the last rows is kept in fast memory, and each core copies the rows at the border before either begins.

*Steal this:* let the height go below zero outside the liquid. Then its edge falls between grid points and looks smooth, on a grid of only 160.

*Where:* [`wet.c`](../firmware/components/lebu_core/src/wet.c).

## 6. A tilt turns, a shake pushes

Shaking has to wake her every time, and tilting never. Force does not tell them apart: a hard tilt and a gentle shake overlap. Turning does. Degrees a second for each g of push came to about 400 for tilts, and at most 160 for shakes. The line is at 270.

A shake is then three changes of direction within half a second. Each one is also a throw, in the direction the hand threw.

*Where:* [`motion.c`](../firmware/components/lebu_core/src/motion.c), and every number in [`motion_tuning.h`](../firmware/components/lebu_core/include/motion_tuning.h).

## 7. Many small sounds

<img src="pictures/pour.webp" width="400" alt="Loose blocks pour from one side of the tilted device to the other.">

Blocks touch each other thousands of times a second. The first version played at most 25 clicks a second, from four samples in a fixed order, and sounded cheap. The samples were not at fault.

Now each step reports its four hardest hits. Each becomes a bead: one of eight sizes, in three versions each, never the same twice running, at a slightly different pitch. Now and then the hardest becomes a soft note instead, low on the left of the screen and high on the right. Twenty-eight can sound at once, and they share a small room, a few hundred samples of echo, which is what makes them one thing rather than many.

It was chosen by ear, from beads, sand, ball bearings and mahjong tiles played over the same pour. [Listen](film.mp4).

*Where:* [`mixer.c`](../firmware/components/lebu_core/src/mixer.c), and [`tools/hear.c`](../tools/hear.c) to run it without the device.

## 8. A real hand, replayed on a desktop

[`hand.csv`](../firmware/tests/recordings/hand.csv) is 73 seconds of one real person holding, shaking and tilting the device, 100 readings a second, straight from its sensor. It runs through the real code in the tests, at 0.85 to 1.3 of its strength and 0.8 to 1.25 of its speed, and it moves the device in the film at the top of the front page.

Before it existed the thresholds were tuned on invented recordings, and the app missed every natural shake its owner made. One recording showed it in a minute. It is one hand, though: an example to pass, not a target to fit.

The core is plain C, takes all its memory at the start, and draws every random number from a seed. So the same input gives the same film, on any computer, and a bug seen once can be seen again.

*Where:* [`tools/preview.c`](../tools/preview.c) for films, [`firmware/tests`](../firmware/tests) for tests, `tools/hand.py` to record your own.

## The map

| Folder | What is in it |
|---|---|
| `firmware/components/lebu_core` | the dog: states, physics, drawing, sound. Plain C, no hardware |
| `firmware/components/lebu_device` | the hardware: motion, sound, storage, vibration, remote tests |
| `firmware/components/lebu_app` | joins the two to the engine |
| `firmware/shared` | Espressif's board support, [with changes](../firmware/shared/CHANGES.md) |
| `design` | the model, the movements and the Blender scripts |
| `tools` | preview, tests, packs, installing, measuring |

How the parts talk to each other, and the format of a pack: [contracts.md](contracts.md).
