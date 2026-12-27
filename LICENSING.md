# Which licence covers what

**The code is open source. The dog is not.** Take the engine and build whatever you like with it, for sale or not. Lebu herself, and the pictures and sounds that make her, you can share and remix with credit, but not sell.

| What | Where | Licence | In short |
|---|---|---|---|
| **The code**, and the words in the guides | everything not listed below: `firmware/`, `tools/`, the scripts in `design/`, `docs/*.md` | [Apache-2.0](LICENSE), © 2026 Raunaq Bose | Use it, change it, sell it. Keep the notices |
| **Lebu**: her shape, sprite, markings and pictures | `design/dogs/`, `design/sprite.txt`, the plush version and `lips()` in `design/model.py`, `design/approved/`, `design/prototype/data.js` and `frames.js`, `art/`, and the packs on the releases page | [CC BY-NC-SA 4.0](LICENSE-ARTWORK), © 2026 Raunaq Bose | Share and remix with credit, under the same licence. No selling |
| The same dog, where the code and tests need a copy of her | `firmware/components/lebu_core/src/sprite.inc`, `firmware/components/lebu_bench/bench_blocks.h` and `assets/`, `firmware/tests/data/`, `firmware/tests/golden/` | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Pictures and films of her** | `docs/pictures/`, `docs/film.mp4` | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Sounds made for her** | `firmware/sounds/`, except the next row | [CC BY-NC-SA 4.0](LICENSE-ARTWORK) | as above |
| **Sounds cut from recordings** | `bark`, `sneeze`, `crunch`, `slurp` and `rub0` to `rub5` in `firmware/sounds/`; all of `design/sound-sources/` | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) | No conditions. [Where they come from](docs/credits.md) |
| Espressif's board support and launcher | `firmware/shared/` | [Apache-2.0](LICENSE), Espressif | [What was changed](firmware/shared/CHANGES.md) |
| stb_image | `tools/third_party/stb_image.h` | MIT or public domain, Sean Barrett and others | Only the desktop preview uses it |

What a firmware build downloads is in [THIRD-PARTY.md](THIRD-PARTY.md).

## Questions people will have

**I made my own dog from photographs, with [the guide](docs/your-dog.md). Whose is it?** Yours, to enjoy, film and share. It grew out of Lebu's card, so it goes out under the same terms as she does: CC BY-NC-SA 4.0, with credit and not for sale. The invented dogs in `design/dogs/` are under them too.

**I want a pet for something I sell.** The engine, the scripts and the pack format are yours to use. Model your own animal from nothing, with a card, a sprite and sounds that did not start from hers, and nothing of her is left in it.

**Can I film her, or post what I made with her?** Yes, please. Credit "Lebu, from ESPgotchi by Raunaq Bose" with a link. If money changes hands for the thing itself, ask first.

**Can I use the name, or a dog who is plainly Lebu, for my product?** Please don't. The licences cover the files. They do not cover the project's name, Lebu's name or her likeness: she is a real dog with a family. Give your pet its own name and its own face, and say what it was built from.
