<!-- ESPgotchi | yungbose/ESPgotchi | change both in tools/readme/project.json, then run: python3 tools/readme/make.py name -->
<p align="center">
  <img src="docs/pictures/title.svg" width="680" alt="ESPgotchi, in the pixels of an old LCD, with a pixel dog looking over the edge">
</p>
<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hero-still.webp">
    <img src="docs/pictures/hero.webp" width="680" alt="A black square device with a green LCD. A hand shakes it: the pixel dog inside rattles, bursts into hundreds of small blocks that pour from side to side as the device tilts, pulls herself together as a block dog and turns into a furry one. A finger strokes her, then pushes her back into the LCD.">
  </picture>
</p>

**A virtual pet you shake out of her screen.** She lands as 524 loose blocks that pour with your hand, pulls herself together, and turns into a small furry dog you can stroke. Her name is Lebu. She runs on the [ESP-Mosaico](https://github.com/esp-mosaico/esp-mosaico-vibe), a 480 × 480 touch screen with a motion sensor, made by Espressif.

[Film with sound](docs/film.mp4) · [Your own dog](docs/your-dog.md) · [Run it](docs/run-it.md) · [How it works](docs/how-it-works.md) · [Device field guide](docs/field-guide.md)

## Make it your own dog

<p align="center">
<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/dogs-still.webp">
  <img src="docs/pictures/dogs.webp" width="680" alt="Four dogs tilt their heads together: Lebu, who is black and white with long hair on her ears; a caramel dog with hanging ears; a white one with black patches and tan eyebrows; a grey, wiry one with a beard.">
</picture>
</p>

Lebu is a real dog. The other three are invented, and each is one small file: a shape, a coat, some markings, the way the ears hang. The movements come free, because every dog here shares one skeleton.

Photograph your dog, open this repository in a coding agent, paste [one prompt](docs/your-dog-prompt.md), and correct what it draws until it is them. **[How to do it, and what to photograph](docs/your-dog.md).**

Rather not do it yourself? Ask [@yungbose on X](https://x.com/yungbose).

## What she does

Every picture is the real app: its own C code, run on a computer and filmed. The device's body and the fingertip are drawn around it.

### Shake, tilt, let go

<!-- loops: shake -->
<table>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/shake-out-still.webp"><img src="docs/pictures/shake-out.webp" width="400" alt="The device is shaken. The pixel dog tumbles inside the LCD and bursts into blocks."></picture><br><b>Shake her out</b><br>She rattles about in the LCD, then bursts out of it.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/pour-still.webp"><img src="docs/pictures/pour.webp" width="400" alt="Loose blocks slide from side to side as the device tilts."></picture><br><b>Tilt</b><br>Her blocks pour to the low side.</td>
</tr>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/gather-still.webp"><img src="docs/pictures/gather.webp" width="400" alt="Blocks whirl up and become a block dog. One block is left on the floor."></picture><br><b>Hold still</b><br>She gathers herself, one block short.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/fur-still.webp"><img src="docs/pictures/fur.webp" width="400" alt="The last block hops into place, then blocks lift off and uncover a furry dog."></picture><br><b>Wait</b><br>The last one hops home, and her fur comes.</td>
</tr>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/ragdoll-still.webp"><img src="docs/pictures/ragdoll.webp" width="400" alt="Shaken hard, she turns into blocks and is thrown about like a rag doll, then flops and stands up."></picture><br><b>Keep shaking</b><br>She goes limp. Stop, and she gets up.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/feed-still.webp"><img src="docs/pictures/feed.webp" width="400" alt="A tap on the bone icon: the pixel dog eats a bone and her third heart fills."></picture><br><b>Tap the bone</b><br>In the LCD she eats, and gets a heart back.</td>
</tr>
</table>

### Turn her over

<!-- loops: turn -->
<table>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/corners-still.webp"><img src="docs/pictures/corners.webp" width="400" alt="The device tips to one side, then the other. She slides down and peeks over the edge."></picture><br><b>Tip her on a corner</b><br>She slides, and holds on to the edge.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hang-still.webp"><img src="docs/pictures/hang.webp" width="400" alt="Upside down, she hangs by her front paws from the frame of the LCD and swings."></picture><br><b>Turn her upside down</b><br>She hangs from the frame by her claws.</td>
</tr>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/look-at-you-still.webp"><img src="docs/pictures/look-at-you.webp" width="400" alt="The device turns left and right. Her head and eyes keep looking at the viewer."></picture><br><b>Turn the screen away</b><br>Her eyes stay on you.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/push-still.webp"><img src="docs/pictures/push.webp" width="400" alt="A finger is held on her. Blocks close over her fur and she is pixels again."></picture><br><b>Press and hold on her</b><br>Block by block, she goes back in.</td>
</tr>
</table>

### Touch her

<!-- loops: touch -->
<table>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/stroke-still.webp"><img src="docs/pictures/stroke.webp" width="400" alt="A finger strokes her. She closes her eyes, leans into it, and hearts float up."></picture><br><b>Stroke her</b><br>Her fur parts, and she leans into your hand.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/lick-still.webp"><img src="docs/pictures/lick.webp" width="400" alt="She trots up, puts her paws on the glass and licks it with a huge tongue. A finger wipes the slime."></picture><br><b>Let her come to you</b><br>She licks the glass. Wipe it off.</td>
</tr>
<tr>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/treat-still.webp"><img src="docs/pictures/treat.webp" width="400" alt="Two taps beside her. She looks up and catches a small bone."></picture><br><b>Tap twice beside her</b><br>She catches a treat.</td>
<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/sleep-still.webp"><img src="docs/pictures/sleep.webp" width="400" alt="A swipe down beside her. She turns round once, curls up to sleep and breathes on the glass, until a tap wakes her."></picture><br><b>Swipe down beside her</b><br>She curls up, and her breath mists the glass.</td>
</tr>
</table>

She also sneezes when you tap her nose, gives a paw, spins, flops over to have her belly rubbed, tilts her head at a voice, and trots up on her own when you have been kind. [Every gesture](docs/run-it.md#what-to-try).

## Run it

**Without the device**, on a Mac or Linux. You need a C compiler and ffmpeg.

```bash
git clone https://github.com/yungbose/ESPgotchi.git
cd ESPgotchi
tools/preview.sh
```

About ten seconds later there is a film of the app in `build/preview/heard.mp4`, with its sound. [What to do with that](docs/run-it.md#without-the-device).

**On an ESP-Mosaico**, you need Espressif's toolkit and two artwork files from the [releases page](../../releases/latest). [Step by step](docs/run-it.md#on-an-esp-mosaico).

**On another ESP board?** Not yet: it runs on the ESP-Mosaico only. The dog herself is plain C and knows nothing of the hardware, so she can be moved, and an ESP32-P4 board looks like the best place to try. [What a port needs](docs/run-it.md#other-boards).

## Make something else with it

| You want to | Start here |
|---|---|
| change how it feels, looks or sounds | [Make it yours](docs/make-it-yours.md): seven changes, smallest first, each one tried |
| put your own dog in it | [Your own dog](docs/your-dog.md) |
| know how a small processor does this | [How it works](docs/how-it-works.md) |
| build another app for the Mosaico | [Field guide](docs/field-guide.md): what the documentation does not say, by symptom |
| point a coding agent at it | [AGENTS.md](AGENTS.md) |
| read how it was made, and what was thrown away | [How it was made](docs/how-it-was-made.md) |

## How it works, in one shake

<p align="center">
  <img src="docs/pictures/one-shake.svg" width="560" alt="A shake travels from the motion sensor, read 100 times a second, to a test that tells a shake from a tilt, to 524 loose blocks. From there it goes two ways. To the glass: 13.5 milliseconds to draw on two cores, 23 to 34 to send, 42.5 pictures a second. To the ear: the four hardest hits of each step, 28 voices, no gaps in 30 minutes.">
</p>

The fur is rendered ahead of time in Blender. The blocks, the LCD, the hair under your finger and the slime on the glass are drawn live. [The ideas worth stealing](docs/how-it-works.md).

## Licence

The code is open source under [Apache-2.0](LICENSE): build on it, sell what you build. Lebu is not: her model, pictures, films and sounds are [CC BY-NC-SA 4.0](LICENSE-ARTWORK), to share and remix with credit, but not to sell. [Which file is which](LICENSING.md).

By [Raunaq Bose](https://x.com/yungbose), made by directing AI models: [who did what](docs/how-it-was-made.md). The ESP-Mosaico is made by Espressif, who have no part in this project. Inspired by the virtual pets of the 1990s.
