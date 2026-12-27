<!-- ESPgotchi | yungbose/ESPgotchi | change both in tools/readme/project.json, then run: python3 tools/readme/make.py name -->
<p align="center">
  <img src="docs/pictures/title.svg" width="460" alt="ESPgotchi, written in the pixels of an old LCD, with a pixel dog looking over the edge">
</p>
<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hero-still.webp">
    <img src="docs/pictures/hero.webp" width="460" alt="A small black device with a furry dog inside. She trots up to the glass and licks it with an enormous tongue, and a finger wipes it clean. Then she is a pixel dog in an LCD, a hand shakes her out, and she falls to pieces, pulls herself together and is furry again.">
  </picture>
</p>

**Turn your ESP-Mosaico into a Tamagotchi of your own pet. Classics with a twist 🤌🏽**

This one is my dog, Lēbu. Feed her, stroke her, tuck her in, and wipe the screen when she licks it. Then give it a shake to get her out of her 2D world.

<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/real-still.webp">
    <img src="docs/pictures/real.webp" width="320" alt="A hand holds up the device with a pixel dog on its screen, then lowers it. The real Lēbu, a small black and white chihuahua, is sitting right behind it.">
  </picture>
</p>

[Watch the 3D film, with sound](https://yungbose.github.io/ESPgotchi/) · [Make your own dog](docs/your-dog.md) · [Get her running](#get-her-running)

## Play with her

<!-- loops -->
<p align="center">
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/stroke-still.webp"><img src="docs/pictures/stroke.webp" width="32%" alt="Stroke her: she shuts her eyes, leans into your finger, and hearts float up."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/lick-still.webp"><img src="docs/pictures/lick.webp" width="32%" alt="Get licked: she trots up, puts her paws on the glass and licks it with an enormous tongue. A finger wipes it off."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/belly-still.webp"><img src="docs/pictures/belly.webp" width="32%" alt="Rub her belly: she flops on her back, and a hind leg kicks while you keep rubbing."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/sneeze-still.webp"><img src="docs/pictures/sneeze.webp" width="32%" alt="Boop her nose: she sneezes and mists the glass."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/treat-still.webp"><img src="docs/pictures/treat.webp" width="32%" alt="Give a treat: two taps beside her, and she catches a small bone in the air."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/sleep-still.webp"><img src="docs/pictures/sleep.webp" width="32%" alt="Tuck her in: a swipe down beside her, and she turns round, curls up and mists the glass with her breath."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/look-at-you-still.webp"><img src="docs/pictures/look-at-you.webp" width="32%" alt="She watches you: the screen turns left and right, and her eyes stay on you."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hang-still.webp"><img src="docs/pictures/hang.webp" width="32%" alt="Turn her over: upside down, she hangs from the frame by her claws."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/corners-still.webp"><img src="docs/pictures/corners.webp" width="32%" alt="Tilt her: she slides into the low corner and peeks over the edge."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/shake-out-still.webp"><img src="docs/pictures/shake-out.webp" width="32%" alt="Shake her out: the pixel dog tumbles round her LCD, bursts out of it and falls to pieces."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/ragdoll-still.webp"><img src="docs/pictures/ragdoll.webp" width="32%" alt="Keep shaking: she flops about like a rag doll, then picks herself up."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/push-still.webp"><img src="docs/pictures/push.webp" width="32%" alt="Push her in: a finger held on her presses her back into the LCD."></picture>
</p>
<!-- /loops -->

She also gives you her paw, spins, and [does a few other things](docs/run-it.md#what-to-try).

## Make it your own dog

<p align="center">
<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/dogs-still.webp">
  <img src="docs/pictures/dogs.webp" width="400" alt="Four dogs tilt their heads together: Lēbu, who is black and white with long hair on her ears; a caramel dog with hanging ears; a white one with black patches and tan eyebrows; a grey, wiry one with a beard.">
</picture>
</p>

The other three were invented to see whether Lēbu's tricks would work on other dogs. **I'll make one free for the first 100 people who [reply to my post on X](https://x.com/yungbose/status/2137222067720163453) with pictures of their pet.** You'll need your own ESP-Mosaico to run it. To do it yourself, give [about ten photos](docs/your-dog.md) and [this prompt](docs/your-dog-prompt.md) to a coding agent such as Claude Code or Codex, and expect to spend an evening telling it that the ears are wrong.

## Get her running

Lēbu is a free app for the [ESP-Mosaico](https://github.com/esp-mosaico/esp-mosaico-vibe), a small touch screen made by Espressif that you buy separately. [Installing her](docs/run-it.md#on-an-esp-mosaico) takes some experience with a command line. If you don't have one, you can [watch the film](https://yungbose.github.io/ESPgotchi/) or make a short one of your own.

<details>
<summary>Film her on a Mac or Linux computer</summary>

You need a C compiler and ffmpeg. The last command prints where it put the film.

```bash
git clone https://github.com/yungbose/ESPgotchi.git
cd ESPgotchi
tools/preview.sh
```

</details>

## For builders

<table align="left"><tr><td width="370">
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/layers-still.webp"><img src="docs/pictures/layers.webp" width="370" alt="A finger strokes the furry dog behind a slimy screen. The device turns and the picture comes apart into panes floating one in front of another: the LCD, her shadow, her tail, her body, the moving hair, the slime and the finger. They go on moving, then close up again."></picture>
<br>Her body and tail were rendered beforehand in Blender, and the app draws the other four layers live, in C. <a href="docs/how-it-works.md#a-frame-layer-by-layer">See how they fit together</a>.
</td></tr></table>
<table align="left"><tr><td width="370">
<a href="https://yungbose.github.io/ESPgotchi/pour.mp4"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/score-still.webp"><img src="docs/pictures/score.webp" width="370" alt="Loose blocks are shaken in a small screen, then pour from side to side and overhead as it turns. Blocks light up as they make a sound, and each sound lands on a scrolling strip as a square. The dark squares are notes: low ones when the blocks are on the left of the screen, high ones when they are on the right."></picture></a>
<br>Each lit block plays one of 24 bead sounds, and some add a note, low on the left of the screen and high on the right. <a href="https://yungbose.github.io/ESPgotchi/pour.mp4">Watch with sound</a> · <a href="docs/how-it-works.md#7-many-small-sounds">See how</a>
</td></tr></table>
<br clear="left">

The Mosaico has no 3D graphics hardware, so the app draws each frame on the main processor, 29 to 60 times a second, while the chip's JPEG decoder unpacks her fur. [How it works](docs/how-it-works.md) follows one shake through the app, and the [field guide](docs/field-guide.md) lists the problems we met on the device.

You can also [change her](docs/make-it-yours.md) looks, sounds and moves, [move her to another board](docs/run-it.md#other-boards), or read [how she was made](docs/how-it-was-made.md). Coding agents should start with [AGENTS.md](AGENTS.md).

## Licence and credits

The code is open source under [Apache-2.0](LICENSE), and you may sell what you build with it. Lēbu, her films and her sounds are [CC BY-NC-SA 4.0](LICENSE-ARTWORK), so share and remix them with credit, but please don't sell her. [Which file is which](LICENSING.md).

Made by [Raunaq Bose](https://x.com/yungbose) with two AI models: GPT-6.3 Astra wrote most of the engine, and Claude Opus 5.6 modelled Lēbu from photos and put it all together. Espressif makes the ESP-Mosaico and has no part in this project. Tamagotchi is a trademark of Bandai, who have no part in it either.
