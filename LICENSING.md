# Which licence covers what

The code is open source, and you may build whatever you like with it, for sale or not. Lēbu herself is under a different licence: you may share and remix her pictures, films and sounds if you give credit, but you may not sell them.

| What | Where | Licence | In short |
|---|---|---|---|
| **The code**, and the words in the guides | everything not listed below: `firmware/`, `tools/`, the scripts in `design/`, `docs/*.md` | [Apache-2.0](LICENSE), © 2026 Raunaq Bose | Use it, change it, sell it. Keep the notices |
| **Lēbu**: her shape, sprite, markings and pictures | `design/dogs/`, `design/sprite.txt`, the plush version and `lips()` in `design/model.py`, `design/approved/`, `design/prototype/data.js` and `frames.js`, `art/`, and the packs on the releases page | [CC BY-NC-SA 4.0](LICENSE-ARTWORK), © 2026 Raunaq Bose | Share and remix with credit, under the same licence. No selling |
| The same dog, where the code and tests need a copy of her | `firmware/components/lebu_core/src/sprite.inc`, `firmware/components/lebu_bench/bench_blocks.h` and `assets/`, `firmware/tests/data/`, `firmware/tests/golden/` | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Pictures and films of her** | `docs/pictures/`, `docs/film.mp4`, `docs/3d-film.mp4`, `docs/pour.mp4` | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Sounds made for her** | `firmware/sounds/`, except the next row | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Sounds cut from recordings** | `bark`, `sneeze`, `crunch`, `slurp` and `rub0` to `rub5` in `firmware/sounds/`; all of `design/sound-sources/` | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) | No conditions. [Where they come from](docs/credits.md) |
| Espressif's board support and launcher | `firmware/shared/` | [Apache-2.0](LICENSE), Espressif | [What was changed](firmware/shared/CHANGES.md) |
| stb_image | `tools/third_party/stb_image.h` | MIT or public domain, Sean Barrett and others | Only the desktop preview uses it |

What a firmware build downloads is in [THIRD-PARTY.md](THIRD-PARTY.md).

## Questions

**I made my own dog from photographs, with [the guide](docs/your-dog.md). Whose is it?** It is yours to enjoy, film and share. Because it is built on Lēbu's card it comes under the same licence as she does, CC BY-NC-SA 4.0, so give credit and don't sell it. The made-up dogs in `design/dogs/` are under that licence too.

**I want a pet for something I sell.** You may use the engine, the scripts and the pack format. Make the animal yourself, with a card, a sprite and sounds that did not start from Lēbu's.

**Can I film her, or post what I made with her?** Yes, please do. Credit "Lēbu, from ESPgotchi by Raunaq Bose" with a link. If you want to charge for it, ask first.

**Can I use the name, or a dog who is plainly Lēbu, for my product?** Please don't. The licences cover the files in this repository, and do not include the project's name, Lēbu's name or her likeness. She is a real dog. Give your pet a name and a face of its own, and say what you built it from.
