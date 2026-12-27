# Your own dog

<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="pictures/dogs-still.webp">
  <img src="pictures/dogs.webp" width="680" alt="Four dogs tilt their heads together: Lēbu, a caramel dog with hanging ears, a white one with black patches, and a grey wiry one.">
</picture>

You can put your own dog in the app without knowing how to model. You take about ten photos, a coding agent does the drawing, and you tell it where the likeness is off. Allow an evening of looking and correcting, plus about two hours in which your computer renders by itself.

1. [Take the photographs](#the-photographs)
2. Get the repository running: [three commands](run-it.md#without-the-device)
3. Open it in a coding agent (Claude Code, Codex or something like them), and paste [the prompt](your-dog-prompt.md)
4. Tell it what is wrong, two or three times, until it looks like your dog

I'll make one free for the first 100 people who [reply to my post on X](https://x.com/yungbose/status/2137222067720163453) with pictures of their pet.

<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="pictures/first-film-still.webp">
  <img src="pictures/first-film.webp" width="400" alt="The caramel dog's first film: a pixel dog with hanging ears is shaken out as caramel and white blocks, gathers into a block dog, turns into fur and tilts her head.">
</picture>

*Caramel is made up. This is her first film, which you reach after the fifth of the seven stages, before the long render.*

## The photographs

![Where to stand: in front, at both corners, at both sides and behind; close to the face from the front and the side; the ears up; the legs and paws; the tail.](pictures/photo-guide.webp)

Ask your dog to sit, and get down until the camera is as high as its eyes. Stand about two metres away and zoom in. A phone held close makes the nose look bigger and the ears smaller, and the agent would measure them wrong. Use soft daylight, by a window or on a cloudy day, without the flash, and find a plain background.

**These six are the least you need.** They show the shape of your dog and its markings from every side:

| | Photograph | What it settles |
|---|---|---|
| 1 | from the front, sitting | how wide the head is, how far apart the eyes, where the blaze and the bib go |
| 2 | the left side, sitting | the length of the muzzle and the back; the markings on that side |
| 3 | the right side | the markings on the other side, which are often different |
| 4 | from behind | the back of the head, the back, and how the tail sits |
| 5 | the face close up, from the front | eyes, nose and the line of the mouth, which matter most for the likeness |
| 6 | the face close up, from the side | how far the muzzle sticks out, and how steep the forehead is |

**These make the likeness better:**

| | Photograph | What it settles |
|---|---|---|
| 7, 8 | both three-quarter views from the front | how it all fits together. You will compare the drafts with these |
| 9 | the ears when something interesting happens | how the ears stand when your dog is alert. The other photos show them relaxed |
| 10 | the front legs and paws | socks, toes, and whether the legs match. Lēbu's do not |
| 11 | the tail | its length, its curl, and the colour of the tip |

Take plenty and keep the best of each. Put them in `my-dog/photos` as JPEG or PNG files. Git ignores that folder, so you cannot commit them by accident.

**Before you use them:**

- **Leave other people out** of the pictures, and anything that shows where you live.
- **Take the location out.** On an iPhone: open the photo, swipe up, tap Adjust beside the map, and remove the location. On a Mac, in Preview: Tools, Show Inspector, the GPS tab, Remove Location Info. A screenshot of the photo works too, because it carries no location.
- **Photographs you give to an AI tool go to the company that runs it.** When a coding agent looks at a photo, it sends it there. The scripts in this project send nothing.

## What you change, and what you keep

Lēbu's looks are described in one file, which we call her card: [`design/dogs/lebu.py`](../design/dogs/lebu.py). The three made-up dogs have cards too. Theirs are shorter, because a card only lists the differences from hers: [`caramel.py`](../design/dogs/caramel.py), [`patch.py`](../design/dogs/patch.py), [`bristle.py`](../design/dogs/bristle.py).

| On the card | In words |
|---|---|
| `SHAPE` | body, head, muzzle, ears, legs and tail, as about seventy ellipsoids |
| `white()` | where the light fur is |
| `DARK`, `LIGHT`, `paint()` | the colours, and a third one if there is one |
| `LENGTH`, `FRINGE`, `CURL`, `STANDS`, `VARIED` | long or smooth, silky or wiry, plain or grizzled |
| `EARS` | how the ears hang when nothing is happening |
| `IRIS`, `NOSE`, `LID` | eyes, nose, eyelids |
| `BLOCKS`, `LOOSE` | the same dog as blocks |

The pixel dog is a drawing in a text file beside the card, `design/dogs/NAME.txt`.

Everything else stays as it is. All the dogs share one skeleton, so your dog can do what Lēbu does, and the blocks turn into fur in the right place because both are made from the same card.

The movements were made to Lēbu's measurements, so look closely wherever your dog touches something. Its paws may stop short of the glass, or a long nose may go through it. The prompt lists the poses to check, and `design/sheet.py --poses` draws them on one sheet:

![Caramel in the twelve poses to check, from leaning into a hand to hanging from the frame.](pictures/dog-poses.webp)

## How long it takes

Measured on a laptop with an Apple M1 Pro. Expect a computer without a graphics card that Blender supports to be much slower.

| | |
|---|---|
| A sheet of drafts, eight views | 47 seconds |
| The twelve poses | 66 seconds |
| The first film of your dog, with a head tilt: 28 pictures | under 4 minutes |
| The 1,334 pictures at full quality | about two hours, worked out from 998 pictures in 1.4 hours. You can stop it and carry on later |
| You, looking and correcting | an evening |

You need [Blender](https://www.blender.org), which is free (4.5 was used here), and Python with numpy and Pillow. You need the device only for the last stage, and you can stop at the film.

## Which dogs are easy

**Easy:** small and medium dogs with a round head and a muzzle that is not too long. Chihuahuas, terriers, spaniels, papillons, pugs with some work on the face, most puppies, most happy mixtures. The coat can have up to three colours, and the ears can stand, fold or hang.

**Harder:** a very long muzzle (greyhounds, collies), because close-ups bring it through the glass. Very short legs or very long ones, because every sitting pose rests on them. Curls like a poodle's. Merle and brindle, whose patterns need a rule of their own in `paint()`. Very large jowls.

**Other animals:** a cat or a rabbit made of blocks is an afternoon's work, but the fur needs real changes to the scripts. See [another animal](make-it-yours.md#7-another-animal).

Your dog will be about 340 pixels high on a small screen, so aim for a good caricature. Get right the two or three things you would tell a stranger to look for.

## Yours

The dog you make from your photographs is yours to enjoy, film and share. It is built on Lēbu's model, so it comes under the same terms as she does, [CC BY-NC-SA 4.0](../LICENSING.md): give credit, and don't sell it. If you post it, please show us.
