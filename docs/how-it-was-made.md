# How it was made

Raunaq Bose made ESPgotchi in three days in December 2026 by directing AI models. The models wrote the code and modelled the dog in Blender. Raunaq Bose chose between their versions, tried each one by hand, and sent most of them back. Lēbu is Raunaq Bose's real chihuahua.

## Who did what

| Part | Who |
|---|---|
| The real-time engine: the LCD, motion and shakes, loose-block physics, the tumbling skeleton, live hair under a finger, touch, sound and vibration, the artwork format, and independent tests | **GPT-6.3 Astra**, through Codex, in eleven jobs |
| The next version's engine: the slime, breath and paw marks on the glass; hanging, swinging, and the picture turned to any angle; her visit to the glass and her moods; artwork larger than memory; the slime her tongue flings off, the blocks knocked loose at an edge, the app that joins it all, its demo and its measurements | **GPT-6.3 Astra**, through Codex, in twenty-two jobs. Claude wrote a first working version of most parts, while Astra could not start on that computer. Astra then took each one over, found real faults (two cores writing into each other's rows, a page of memory reused while it was being read), and rewrote what it judged worth rewriting |
| How she is shaken, and how she sounds: telling a shake from a tilt, blocks that stay loose while you play, the floppy dog, the heap she lands in, the block left behind; and the sound player with 28 voices and a small room | **GPT-6.3 Astra**, through Codex, in two more jobs, which makes thirty-five. After Raunaq Bose had tried it by hand, Claude retuned her throws, her slide from corner to corner, her glances and her sleep |
| Tests of those parts | mostly **Claude Sonnet**, from the written design, before the code. Astra added more |
| The Blender model of Lēbu, her coat and her movement; how the parts join; the opening; what was measured and fixed on the device | **Claude Opus 5.6**, through Claude Code |
| Direction, taste and the real dog | **Raunaq Bose** |

Each job started from a one-page brief that gave its purpose, its limits, its interface and its tests. Up to four jobs ran at once, each in its own copy of the repository. When a job was finished, a model that had not written it reviewed the code with fuzzing and sanitisers.

## What was thrown out

### The opening
In the first version the blocks fell and became a dog straight away, and it went by too fast to enjoy. She now rattles about inside the LCD, bursts out, and stays in pieces for as long as you play with them.

A pixel shadow of her stayed on the LCD while she was out, and it looked like a mistake.

### Her looks
- The mouth took the longest. Curved up it looked smug and curved down it looked grumpy, and in the end a short, nearly flat line low on the muzzle was right.
- With bold freckles she looked like a Dalmatian. Lēbu's are fine, like salt and pepper.
- The first nose was a shiny oval. Lēbu's is squarer, matt and charcoal, and it took a view from the side to see what was wrong.
- Long fur all the way up the ears made them look like feather dusters. The long hair now grows only from the base.
- White had spread over her shoulders and both front legs. It belongs on a narrow bib, one front leg from the elbow down, and the toes.
- Her worried face, with flat ears and a sideways look, turned out to be the most like her.
- We modelled a plush version too, and dropped it for the lifelike one.

Early on Raunaq Bose was shown pairs of pictures that hardly differed and could not choose between them. Clearly different options worked better.

### Sound
She used to murmur when she was stroked, which was creepy, so stroking is silent now. A bark, a sneeze and a crunch made from sine waves sounded odd, and recordings replaced them. The squeak of a wiped window was made from the same note as her own squeak and sounded like a whimper, so that is a recording too.

### The lick
The slime went through five versions. Raunaq Bose liked the streaks in the first and not the small beads around them. Later ones were too thick and glassy, or too faint to see. We settled it by putting four side by side and taking the third row, which has the colours of the screen's own lights in the drops.

![Four kinds of slime, in rows: bold, bold with prisms, bold with screen lights, and thin and clear.](../design/approved/lick-options.jpg)

Her first tongue hung below her chin and never touched the glass. To make the lick funny she now waits, sticks out a tongue that is far too big, presses it flat, throws her whole head into it, and then stares at you. The flying drops were painted into her pictures at first and looked as if they came from another cartoon. The engine makes them from the same slime now.

### Ideas that were too clever
- **Wiping** used to leave ridges, strings and thrown drops. It looked wrong to anyone who has wiped a window, so the glass now comes clean.
- **Turning her whole body** to face you took 245 pictures, and she looked like a model on a turntable. Moving only her eyes and head took 21 pictures that already existed, and it looks more alive.
- **A warm glow** on the floor at each bounce looked like orange balls.
- **Going to sleep** took two swipes, and she got up between them. One swipe does it now.
- **Landing on her feet** as soon as a shake ended made her stand up while Raunaq Bose was still shaking her.

### When the numbers looked fine
Twice the measurements passed and the person holding the device said something was wrong. The first time her animation stuttered at a perfect frame rate, because the pictures inside the frames arrived late and the app did not count those. The second time the shake detector passed its tests on invented recordings and missed Raunaq Bose's natural and gentle shakes. The app now counts late pictures, and the tests use a recording of a real hand.
