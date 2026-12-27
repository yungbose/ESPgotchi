# How it was made

By one person who directed AI models, over three days in December 2026. Raunaq Bose chose, tried every version by hand, and said no a great deal. The models wrote the code and made the model of the dog. Lebu is Raunaq Bose's real chihuahua.

## Who did what

| Part | Who |
|---|---|
| The real-time engine: the LCD, motion and shakes, loose-block physics, the tumbling skeleton, live hair under a finger, touch, sound and vibration, the artwork format, and independent tests | **GPT-6.3 Astra**, through Codex, in eleven jobs |
| The next version's engine: the slime, breath and paw marks on the glass; hanging, swinging, and the picture turned to any angle; her visit to the glass and her moods; artwork larger than memory; the slime her tongue flings off, the blocks knocked loose at an edge, the app that joins it all, its demo and its measurements | **GPT-6.3 Astra**, through Codex, in twenty-two more. For most parts a first working version was written by Claude, while Astra could not start on that computer. Astra then took each one over, found real faults (two cores writing into each other's rows, a page of memory reused while it was being read), and rewrote what it judged worth rewriting |
| How she is shaken, and how she sounds: telling a shake from a tilt, blocks that stay loose while you play, the floppy dog, the heap she lands in, the block left behind; and the sound player with 28 voices and a small room | **GPT-6.3 Astra**, through Codex, in two more: thirty-five in all. After Raunaq Bose had tried it by hand, Claude retuned her throws, her slide from corner to corner, her glances and her sleep |
| Tests of those parts | mostly **Claude Sonnet**, from the written design, before the code. Astra added more |
| The Blender model of Lebu, her coat and her movement; how the parts join; the opening; what was measured and fixed on the device | **Claude Opus 5.6**, through Claude Code |
| Direction, taste, the real dog, and every "no, try again" | **Raunaq Bose** |

Each job was one page: what it is for, what it must not touch, the interface, and the tests, written first. Up to four ran side by side, each in its own copy of the repository. Nobody judged their own work: a model from another family read it, with fuzzing and sanitisers.

## What was rejected, and why

This is the more useful half.

### The opening
In the first version the blocks fell and turned into a dog at once. It was correct, and had no moments in it. Now each stage has its own: she rattles, still flat, inside the LCD; bursts out; pours about for as long as you like; gathers when you are still.

A pixel shadow of her was left on the LCD while she was out. It read as a mistake.

### Her looks
- The mouth took longest. Curved up it was smug, curved down it was grumpy. A short, nearly flat line low on the muzzle was right.
- Bold freckles made a Dalmatian. Fine salt and pepper was right.
- The nose was first an oval, shiny one. Hers is squarer, matt and charcoal. From the front it looked right long before it did from the side.
- Long fur all the way up the ears made feather dusters. Short and pointed above, with wisps only at the base.
- White was everywhere at first. It belongs on a narrow bib, one front leg from the elbow down, and the toes.
- "Worried", with flat ears and a sideways look, turned out to be the most like her of all.
- A plush version was modelled and thrown away. The lifelike one was better at being funny.

Showing two versions that differed slightly was no use to anyone. Show options that differ clearly, or one.

### Sound
A contented murmur when she was stroked was creepy. Being stroked is silent now. A bark, a sneeze and a crunch made from sine waves were weird: they are recordings now. The squeak of a wiped window, made from the same note as her squeak, was heard as a whimper. The rule that came out of it: for anything people know from life, use a recording; for a toy's own noises, make them.

### The lick
Five versions of the slime. The first streaks were liked and the small beads around them were not. Thick, glassy drool was too much. A thin, cloudy film was too faint. Four options side by side settled it: bold, with the colours of the screen's own lights in the drops.

![Four kinds of slime, in rows: bold, bold with prisms, bold with screen lights, and thin and clear.](../design/approved/lick-options.jpg)

Then her tongue. The first one hung below her chin and never pressed on anything. What makes a lick funny is a wait, a tongue that is far too big, flat on the glass, the whole head throwing it, and then a blank stare. Drops flying off were painted into the pictures as clear bubbles, and looked like a different cartoon. Now the engine makes them from the same slime, and anything wet comes from there.

### Clever things nobody asked for
- **Physics of wiping**, with ridges, strings and thrown drops. A wet window is what a finger expects. It wipes clean now.
- **Turning her whole body** to face the viewer took 245 pictures and a lot of work on loading them, and looked like a model on a turntable. Only her eyes and head move now, with 21 pictures that existed already. It is simpler, smoother and more alive.
- **A warm glow** on the floor at every bounce was seen as strange orange balls.
- **Two swipes to sleep**, one to lie down and one to curl up, had her getting up in between. It is one swipe.
- **Landing on her feet** the moment a shake ended was made for good reasons, and she stood up in the middle of it.

### Being wrong with good numbers
Twice, every measurement was green, and the person holding the device said that something was wrong. Both times that was right. In one case the frame rate was perfect, the pictures inside the frames were late, and nobody was counting those. Another time the shake detector passed every test, and missed every natural and every gentle shake of the only hand that mattered: the tests used invented recordings.

So: if somebody sees it, it is there. Then find out what the test was measuring instead.
