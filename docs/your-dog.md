# Your own dog

<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="pictures/dogs-still.webp">
  <img src="pictures/dogs.webp" width="680" alt="Four dogs tilt their heads together: Lebu, a caramel dog with hanging ears, a white one with black patches, and a grey wiry one.">
</picture>

You do not have to know how to model. You need photographs, a coding agent, a computer that can be left alone for an evening, and an eye for your own dog. That last part is the one nobody else can do.

1. [Take the photographs](#the-photographs)
2. Get the repository running: [three commands](run-it.md#without-the-device)
3. Open it in a coding agent (Claude Code, Codex or something like them), and paste [the prompt](your-dog-prompt.md)
4. Tell it what is wrong, two or three times, until it is them

**Rather have it made for you?** Ask [@yungbose on X](https://x.com/yungbose) and send some pictures.

<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="pictures/first-film-still.webp">
  <img src="pictures/first-film.webp" width="400" alt="The caramel dog's first film: a pixel dog with hanging ears is shaken out as caramel and white blocks, gathers into a block dog, turns into fur and tilts her head.">
</picture>

*Caramel, who does not exist, in her first film: what you have after the fifth stage, before the long render.*

## The photographs

![Where to stand: in front, at both corners, at both sides and behind; close to the face from the front and the side; the ears up; the legs and paws; the tail.](pictures/photo-guide.webp)

**How to stand.** Your dog sits. You get down until the camera is as high as its eyes. Stay about two metres away and zoom in: a phone held close swells the nose and shrinks the ears, and every measurement taken from it is wrong. Soft daylight, by a window or under a cloud. No flash. Something plain behind.

**At least six.** With these the shape and the markings are known, and nothing has to be guessed twice:

| | Photograph | What it settles |
|---|---|---|
| 1 | from the front, sitting | how wide the head is, how far apart the eyes, where the blaze and the bib go |
| 2 | the left side, sitting | the length of the muzzle and the back; the markings on that side |
| 3 | the right side | the other side. Dogs are not symmetrical |
| 4 | from behind | the back of the head, the back, and how the tail sits |
| 5 | the face close up, from the front | eyes, nose, the line of the mouth. This is where a likeness is won or lost |
| 6 | the face close up, from the side | how far the muzzle sticks out, and how steep the forehead is |

**Better with these too:**

| | Photograph | What it settles |
|---|---|---|
| 7, 8 | both three-quarter views from the front | how it all fits together. The drafts are judged against these |
| 9 | the ears when something interesting happens | most dogs have two pairs of ears. One photograph each, relaxed and alert |
| 10 | the front legs and paws | socks, toes, and whether the legs match. Lebu's do not |
| 11 | the tail | its length, its curl, and the colour of the tip |

Take ten of each and keep one. Then put them in `my-dog/photos`, as JPEG or PNG. Git ignores that folder, so they cannot be committed by accident.

**Before you use them:**

- **Leave other people out**, and anything that shows where you live.
- **Take the location out.** On an iPhone: open the photo, swipe up, tap Adjust beside the map, and remove the location. On a Mac, in Preview: Tools, Show Inspector, the GPS tab, Remove Location Info. A screenshot of a photograph has none either.
- **Photographs you give to an AI tool go to the company that runs it.** A coding agent that looks at them sends them there. This project itself sends nothing anywhere.

## What changes, and what comes free

Almost everything that makes Lebu look like herself is on one card: [`design/dogs/lebu.py`](../design/dogs/lebu.py). The three invented dogs are cards too, shorter ones, because a card only has to say where it differs from hers: [`caramel.py`](../design/dogs/caramel.py), [`patch.py`](../design/dogs/patch.py), [`bristle.py`](../design/dogs/bristle.py).

| On the card | In words |
|---|---|
| `SHAPE` | body, head, muzzle, ears, legs and tail, as about seventy ellipsoids |
| `white()` | where the light fur is |
| `DARK`, `LIGHT`, `paint()` | the colours, and a third one if there is one |
| `LENGTH`, `FRINGE`, `CURL`, `STANDS`, `VARIED` | long or smooth, silky or wiry, plain or grizzled |
| `EARS` | how the ears hang when nothing is happening |
| `IRIS`, `NOSE`, `LID` | eyes, nose, eyelids |
| `BLOCKS`, `LOOSE` | the same dog as blocks |

Beside it is one drawing by hand: `design/dogs/NAME.txt`, the pixels.

**You get for nothing:** every movement, because all the dogs share one skeleton; the change from blocks to fur, which lines up because both are made from the same card; the physics, the sound, the slime, the touch.

**You have to look at:** the places where she touches something. The movements were made to Lebu's measurements, so paws may stop short of the glass, or a long nose go through it. The prompt has the list, and `design/sheet.py --poses` draws them on one sheet:

![Caramel in the twelve poses to check, from leaning into a hand to hanging from the frame.](pictures/dog-poses.webp)

## How long it takes

Measured on a laptop with an Apple M1 Pro. A computer without a graphics card that Blender knows will be several times slower.

| | |
|---|---|
| A sheet of drafts, eight views | 47 seconds |
| The twelve poses | 66 seconds |
| The first film of your dog, with a head tilt: 28 pictures | under 4 minutes |
| Every picture, at full quality: 1,334 | about two hours, by itself. It can stop and carry on |
| You, looking and correcting | an evening. Most of a likeness is in the third round |

You need [Blender](https://www.blender.org), which is free (4.5 was used here), and Python with numpy and Pillow. You do not need the device until the very end, and not even then if a film is what you want.

## Which dogs are easy

**Easy:** small to middling dogs with a round head and a muzzle that is not too long. Chihuahuas, terriers, spaniels, papillons, pugs with some work on the face, most puppies, most happy mixtures. Any colour, one to three of them. Ears that stand, fold or hang.

**Harder:** a very long muzzle (greyhounds, collies), because close-ups bring it through the glass. Very short legs or very long ones, because every sitting pose rests on them. Curls like a poodle's. Merle and brindle, whose patterns need a rule of their own in `paint()`. Very large jowls.

**Not a dog:** a cat or a rabbit can be blocks in an afternoon, but its fur needs real changes: [another animal](make-it-yours.md#7-another-animal).

She sits in a small screen, about 340 pixels high. A likeness here is a good caricature and not a portrait: the two or three things you would tell a stranger to look for.

## Yours

A dog made this way from your own photographs is yours to enjoy, film and share. Since it grows out of Lebu's model it travels under the same terms as she does, [CC BY-NC-SA 4.0](../LICENSING.md): with credit, and not for sale. We would love to see it.
