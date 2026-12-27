# How it works

This page is for people who build things. It follows one shake through the app, takes [one frame apart](#a-frame-layer-by-layer), and then explains eight techniques you can use in a project of your own. The chip has two cores at 320 MHz, 32 MB of memory and no 3D graphics hardware. The numbers were taken on the device and come from [measurements.md](measurements.md), unless the text says otherwise.

<img src="pictures/one-shake.svg" width="560" alt="A shake travels from the motion sensor, read 100 times a second, to a test that tells a shake from a tilt, to 524 loose blocks. From there it goes two ways. To the glass: 13.5 milliseconds to draw on two cores, 23 to 34 to send, 42.5 pictures a second. To the ear: the four hardest hits of each step, 28 voices, no gaps in 30 minutes.">

1. [One model for the blocks and the fur](#1-one-model-for-the-blocks-and-the-fur)
2. [Drawing by rows on two cores](#2-drawing-by-rows-on-two-cores)
3. [Decoding pictures in time](#3-decoding-pictures-in-time)
4. [Hair under a finger](#4-hair-under-a-finger)
5. [Slime that bends the picture](#5-slime-that-bends-the-picture)
6. [Telling a shake from a tilt](#6-telling-a-shake-from-a-tilt)
7. [Many small sounds](#7-many-small-sounds)
8. [A recorded hand on a desktop](#8-a-recorded-hand-on-a-desktop)

## A frame, layer by layer

<picture><source media="(prefers-reduced-motion: reduce)" srcset="pictures/layers-still.webp"><img src="pictures/layers.webp" width="400" alt="A finger strokes the furry dog behind a slimy screen. The device turns and the picture comes apart into panes floating one in front of another: the LCD, her shadow, her tail, her body, the moving hair, the slime and the finger. They go on moving, then close up again."></picture>

While you stroke her behind a slimy screen, `lebu_draw()` in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c) builds each frame from the back to the front:

| Layer | Where it comes from |
|---|---|
| the LCD | drawn live by `lcd.c`, except where her body will cover it, with a warm glow on the floor in front |
| her shadow | made from the outline of the pictures in front of it, so it moves when she does |
| her tail | a picture rendered in Blender, chosen for the angle of the wag |
| her body | a picture rendered in Blender, bent a little so that she breathes and leans between two poses |
| the moving hair | up to 1,197 hairs, drawn live where your finger has been ([section 4](#4-hair-under-a-finger)) |
| the slime | drawn live over all of it ([section 5](#5-slime-that-bends-the-picture)) |

The hearts that float up go between the hair and the slime. In the picture they share a pane with the hair.

[`tools/take_apart.c`](../tools/take_apart.c) made these layers with the app's own functions. It draws the tail, the body, the hair and the slime twice, over black and over white, and the difference shows how much each covers. The shadow is the difference between the LCD with it and without it. Put together again, the layers differ from the app's frame by less than half a step in 255 on average, measured where there is no slime. The slime is the exception, because a layer on its own has nothing behind it to bend. The panes and the dark patches behind the slime were added so that you can see it, and the picture plays at half speed while it is apart.

## 1. One model for the blocks and the fur

<img src="pictures/gather.webp" width="300" alt="Loose blocks fly together into a block dog. Then the blocks lift off from her nose outwards, and the same dog in fur is underneath, in the same place.">

When the blocks turn into fur, the furry dog has to stand exactly where the block dog stood. Both are therefore made from the same file, a [card](../design/dogs/lebu.py) that describes her as about seventy ellipsoids. Blender melts the ellipsoids into a skin and grows 194,000 hairs on it. Filled with cubes, the same ellipsoids give the block dog, which has 1,496 of them. [`design/lebu.py`](../design/lebu.py) and [`vec.h`](../firmware/components/lebu_core/include/vec.h) use one camera with the same focal length, so the two dogs overlap on the screen.

They also share a skeleton. Each rendered picture is stored with 30 numbers that give the pose of nine limbs, and the block dog takes that pose before she falls apart. A shake can therefore interrupt any move.

If you ever need to hide the change between two ways of drawing something, try making both from one source.

## 2. Drawing by rows on two cores

Every drawing function takes a band of rows, from `y0` to `y1`, and only reads what the last step prepared. The device calls it twice at the same time, with the top of the screen on one core and the bottom on the other. After each frame it moves the border a little towards the slower half. The two halves write to different rows, so they need no locks.

The second core helps less than you might hope, because both wait for the same memory: 1,489 cubes went from 14.3 ms to 11.9. Two other changes helped more. The app draws each layer 24 rows at a time, so that the rows stay in the cache, and it works out beforehand which pixels her body will cover and leaves those undrawn.

It also sends only the part of the screen that changed. A whole frame takes 23 to 34 ms to send, which the panel rounds up to two refreshes, or 29.7 frames a second. The LCD alone runs at 59.6.

The code is `lebu_draw()` in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c).

## 3. Decoding pictures in time

Her fur is 1,334 rendered pictures in 28 MB. Each is a pair of JPEGs, one for colour and one for transparency, and the chip decodes a pair in 7.8 ms on average.

An early version asked the decoder for the picture that was due at that moment. The picture was ready one frame later, when the next one was already due, so the app never showed it. For two installs all 120 pictures of one scene were late, while the frame rate stayed at 29.7. Three rules fixed it:

- Ask for pictures that can still arrive in time, the nearest first.
- When one is late, show the newest picture that is ready.
- While a finger is on her, ask for where she will be over the next eighth of a second.

The first two rules cut the late pictures in that scene from 120 of 120 to 15 of 116. The third cut them from 65 to 1 while she is stroked.

The code is `prefetch()` and `fetch_frame()` in [`lebu.c`](../firmware/components/lebu_core/src/lebu.c), and [`sprites.c`](../firmware/components/lebu_core/src/sprites.c).

## 4. Hair under a finger

<img src="pictures/stroke.webp" width="300" alt="A finger strokes the dog. Fur parts under it, and she leans in.">

This chip cannot move a whole coat, so the app moves only the hair you touch. We cut about 4,000 hairs out of the finished render and kept each one's position in space, the direction of the skin under it and its colour. When your finger passes over them they become damped springs, drawn on top of the picture. Once they stop, the app goes back to showing the picture alone.

The light on a hair depends on the way it lies, so her coat changes its shine as you brush it.

The only slow frames in a long stroke came from this. With 1,197 hairs moving, a step cost 8 ms on one core, and a late frame ran two steps, which made the next frame late too. The hairs now move once a frame, on both cores.

The code is in [`hair.c`](../firmware/components/lebu_core/src/hair.c).

## 5. Slime that bends the picture

<img src="pictures/lick.webp" width="300" alt="She licks the glass from the inside. Slime runs down it, bending the picture behind, and a finger wipes it.">

The app stores the slime as a grid of heights, 160 by 160, one for every three pixels. Her tongue raises the heights, gravity pulls them down the screen and your finger scrapes them off. To draw a pixel, the app takes the slope of the slime there, shifts the picture behind it by that much, and adds a highlight. The red, green and blue specks in the drops imitate the sub-pixels of a screen seen through water.

The slime is drawn over the finished frame in the same memory, so a row has to be copied before it is bent, because its neighbours still need the original. The app keeps a ring of recent rows in fast memory, and copies the rows at the border before the two cores start.

The heights may go below zero outside the slime. That puts the outline between grid points, which is why it looks smooth on such a coarse grid.

The code is in [`wet.c`](../firmware/components/lebu_core/src/wet.c).

## 6. Telling a shake from a tilt

A shake should wake her and a tilt should not. Force alone cannot separate them, since a hard tilt pushes as much as a gentle shake. The gyro can: we divided how fast the device turns by how hard it is pushed, and got about 400 degrees a second for each g in tilts, against 160 at most in shakes. The app draws the line at 270.

It counts a shake when the hand changes direction three times within half a second. While she is in pieces or limp, each change of direction also throws her the way the hand moved.

The code is in [`motion.c`](../firmware/components/lebu_core/src/motion.c), and the numbers are in [`motion_tuning.h`](../firmware/components/lebu_core/include/motion_tuning.h).

## 7. Many small sounds

<a href="https://yungbose.github.io/ESPgotchi/pour.mp4"><picture><source media="(prefers-reduced-motion: reduce)" srcset="pictures/score-still.webp"><img src="pictures/score.webp" width="400" alt="Loose blocks are shaken in a small screen, then pour from side to side and overhead as it turns. Blocks light up as they make a sound, and each sound lands on a scrolling strip as a square. The dark squares are notes: low ones when the blocks are on the left of the screen, high ones when they are on the right."></picture></a>

The blocks touch each other thousands of times a second. In the first version they made at most 25 clicks a second, from four samples in a fixed order, and it sounded cheap.

The physics now reports its four hardest hits at each step, and the mixer can turn each into the sound of a bead. There are eight sizes of bead in three versions each, played at slightly different pitches. The hardest hit sometimes gets a soft note, which is lower on the left of the screen and higher on the right. In the picture, a dark square is a note and a pale one is a bead. There is room for 28 sounds at once, and they go through a short echo that makes them seem to come from one small box.

We picked the beads by ear, after hearing them beside sand, ball bearings and mahjong tiles over the same recording of the physics. You can [watch the pour above with sound](https://yungbose.github.io/ESPgotchi/pour.mp4), or hear it in the [longer film](https://yungbose.github.io/ESPgotchi/film.mp4).

The code is in [`mixer.c`](../firmware/components/lebu_core/src/mixer.c), and [`tools/hear.c`](../tools/hear.c) runs it on a computer. [`tools/score.c`](../tools/score.c) runs the same physics and mixer, with a shake and turns we scripted, without the rest of the app. It writes down which block made which sound. The picture is made from that. We drew the blocks as plain squares without her LCD behind them, darkened the silent ones, and wrote "low" and "high" on the screen.

## 8. A recorded hand on a desktop

[`hand.csv`](../firmware/tests/recordings/hand.csv) holds 73 seconds of one person holding, shaking and tilting the device, 100 readings a second from its own sensor. The tests run it through the app at 0.85 to 1.3 of its strength and 0.8 to 1.25 of its speed. The shaking in the README comes from the same file.

We had tuned the first shake detector on invented recordings, and it missed the owner's natural and gentle shakes. The recording showed why within a minute. It is still only one hand, so the tests allow a margin on either side of it.

The core takes its memory once, at the start, and draws its random numbers from a seed. The same input therefore gives the same film on any computer, and you can replay a bug as often as you need.

[`tools/preview.c`](../tools/preview.c) makes the films, [`firmware/tests`](../firmware/tests) holds the tests, and `tools/hand.py` records a hand of your own.

## Where things are

| Folder | What is in it |
|---|---|
| `firmware/components/lebu_core` | the dog: states, physics, drawing and sound, in plain C with no hardware |
| `firmware/components/lebu_device` | the hardware: motion, sound, storage, vibration, remote tests |
| `firmware/components/lebu_app` | connects the two to the engine |
| `firmware/shared` | Espressif's board support, [with changes](../firmware/shared/CHANGES.md) |
| `design` | the model, the movements and the Blender scripts |
| `tools` | preview, tests, packs, installing, measuring |

[contracts.md](contracts.md) describes how the parts talk to each other, and the format of a pack.
