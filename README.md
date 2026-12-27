<!-- ESPgotchi | yungbose/ESPgotchi | change both in tools/readme/project.json, then run: python3 tools/readme/make.py name -->
<p align="center">
  <img src="docs/pictures/title.svg" width="460" alt="ESPgotchi, written in the pixels of an old LCD, with a pixel dog looking over the edge">
</p>
<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hero-still.webp">
    <img src="docs/pictures/hero.webp" width="460" alt="A small black device with a dog inside. She trots up to the glass and licks it with an enormous tongue, and a finger wipes it clean. Then a hand shakes a pixel dog out of her LCD; she falls apart, pulls herself together and turns furry.">
  </picture>
</p>

Lebu is a virtual pet, modelled on a real chihuahua, who lives in a screen that fits in your hand. You shake her out of it, stroke her, feed her and put her to bed, and now and then she comes up and licks the glass.

[Watch her with the sound on](docs/film.mp4) · [Make your own dog](docs/your-dog.md) · [Get her running](#get-her-running)

## Play with her

<!-- loops -->
<p align="center">
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/stroke-still.webp"><img src="docs/pictures/stroke.webp" width="32%" alt="Stroke her: she shuts her eyes, leans into your finger, and hearts float up."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/lick-still.webp"><img src="docs/pictures/lick.webp" width="32%" alt="Get licked: she trots up, puts her paws on the glass and licks it with an enormous tongue. A finger wipes it off."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/treat-still.webp"><img src="docs/pictures/treat.webp" width="32%" alt="Give a treat: two taps beside her, and she catches a small bone in the air."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/sleep-still.webp"><img src="docs/pictures/sleep.webp" width="32%" alt="Bedtime: a swipe down beside her, and she turns round, curls up and mists the glass with her breath."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/look-at-you-still.webp"><img src="docs/pictures/look-at-you.webp" width="32%" alt="She sees you: the screen turns left and right, and her eyes stay on the person looking."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/hang-still.webp"><img src="docs/pictures/hang.webp" width="32%" alt="Upside down: she hangs from the frame by her claws."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/corners-still.webp"><img src="docs/pictures/corners.webp" width="32%" alt="Tip her over: she slides into the low corner and peeks over the edge."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/shake-out-still.webp"><img src="docs/pictures/shake-out.webp" width="32%" alt="Shake her out: a pixel dog tumbles round her little LCD and bursts out of it."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/pour-still.webp"><img src="docs/pictures/pour.webp" width="32%" alt="Tilt her: while she is in pieces, the pieces pour from side to side."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/gather-still.webp"><img src="docs/pictures/gather.webp" width="32%" alt="Hold still: the pieces fly together into a dog, one is late and hops home, and her fur comes back."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/ragdoll-still.webp"><img src="docs/pictures/ragdoll.webp" width="32%" alt="Keep shaking: she flops about like a rag doll, then picks herself up."></picture>
<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/push-still.webp"><img src="docs/pictures/push.webp" width="32%" alt="Push her in: a finger held on her presses her back into the LCD."></picture>
</p>
<!-- /loops -->

She also gives a paw, spins, and sneezes if you tap her nose. [The whole list](docs/run-it.md#what-to-try).

## Make it your own dog

<p align="center">
<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/dogs-still.webp">
  <img src="docs/pictures/dogs.webp" width="290" alt="Four dogs tilt their heads together: Lebu, who is black and white with long hair on her ears; a caramel dog with hanging ears; a white one with black patches and tan eyebrows; a grey, wiry one with a beard.">
</picture>
</p>

Caramel, Patch and Bristle are made up, to check that Lebu's tricks suit other dogs. For yours, take [about ten photos](docs/your-dog.md), paste [this prompt](docs/your-dog-prompt.md) into a coding agent, and tell it what is wrong until it looks right. If you want one made for you, send your pictures to [@yungbose on X](https://x.com/yungbose).

## Get her running

Lebu runs on the ESP-Mosaico, a small touch screen from Espressif: [install her](docs/run-it.md#on-an-esp-mosaico). Without one, a Mac or Linux computer with a C compiler and ffmpeg can film the same app in about ten seconds.

```bash
git clone https://github.com/yungbose/ESPgotchi.git
cd ESPgotchi
tools/preview.sh
```

## For builders

The app is plain C. The Mosaico has no 3D graphics hardware, so its processor draws the blocks, the moving hair and the slime itself, at 29 to 60 frames a second, over fur rendered in Blender. The loops above are that code, filmed on a computer.

- [Make it yours](docs/make-it-yours.md): feel, looks, sounds, moves
- [How it works](docs/how-it-works.md): one shake, with the times
- [Field guide](docs/field-guide.md): the Mosaico, by symptom
- [Other boards](docs/run-it.md#other-boards): none yet, a P4 perhaps
- [How it was made](docs/how-it-was-made.md), and what was thrown out
- [AGENTS.md](AGENTS.md), for your coding agent

## Licence and credits

The code is open source under [Apache-2.0](LICENSE), and you may sell what you build with it. Lebu, her films and her sounds are [CC BY-NC-SA 4.0](LICENSE-ARTWORK): share and remix them with credit, but please don't sell her. [Which file is which](LICENSING.md).

By [Raunaq Bose](https://x.com/yungbose), with AI models. Espressif makes the ESP-Mosaico and has no part in this. Inspired by the virtual pets of the 1990s.
