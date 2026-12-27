# For coding agents

ESPgotchi is a virtual pet for the ESP-Mosaico (ESP32-S31, 480 x 480 touch screen, motion sensor). You can do nearly everything without the device, because the app's core is plain C and `tools/preview.sh` films it on a desktop.

## Commands
| To | Run | Needs |
|---|---|---|
| see the app | `tools/preview.sh` | a C compiler, ffmpeg. About 10 s; prints the film's path |
| see one thing | `tools/preview.sh PACK OUT_DIR < SCRIPT` | the same. Commands: top of `tools/preview.c`. Examples: `tools/films/`, `tools/readme/films/` |
| look at a moment | a `TIME shot NAME` line in the script | Python with numpy and Pillow. Writes `OUT_DIR/NAME.png` |
| see one layer of a frame | `tools/take_apart.sh PACK OUT_DIR FROM TO < SCRIPT` | a C compiler. About 440 MB of raw pictures a second |
| see which block makes which sound | `tools/score.sh PACK OUT_DIR < SCRIPT` | a C compiler, ffmpeg |
| test | `tools/test.sh [PATTERN]` | CMake, Python with numpy and Pillow. 28 tests, with sanitisers |
| change artwork in a pack | `python3 tools/repack.py BASE.pak OUT.pak ...` | Pillow |
| draft a dog | `python3 design/sheet.py NAME OUT.png` | Blender |
| build or install firmware | `tools/dev.sh` | Espressif's toolkit, and for most of it the device: `docs/run-it.md` |

`art/starter.pak` is in the repository. It has no close-ups (`visit`), no hanging (`roll` past about 40 degrees) and no `paw`, `spin`, `lie`, `flop`, `rub` or `shake` moves. The full pack is a release download.

After any change to what is drawn, take shots and look at them, because the tests do not judge how it looks.

## Where things are
- `firmware/components/lebu_core`: the dog. `lebu.c` is the states, `scene.c` the glass, the edge and her moods, `spill.c` the loose blocks, `ragdoll.c` the block dog, `wet.c` the slime, `hair.c` the fur under a finger, `mixer.c` the sound, `motion.c` shakes and tilts.
- `firmware/components/lebu_device`: the hardware. `firmware/shared`: Espressif's board support, with changes listed in `CHANGES.md`.
- `design/dogs/NAME.py`: a dog's looks. `design/rig.py`: the skeleton and the moves. `design/moves.py`: the moves at the glass and the edge. `design/lebu.py`: runs inside Blender.
- Colours of the blocks: `coat[]` in `ragdoll.c` for the block dog, `spill_colour()` in `spill.c` for loose blocks.
- `docs/contracts.md`: the pack format, coordinates, and the rules for drawing on two cores.
- `docs/field-guide.md`: read it before you touch anything that runs on the device.

## Rules
- `lebu_core` is C11 and `math.h` only: no hardware, operating system or engine headers, no `malloc` outside `lebu_create`, no `printf`, no `rand`, single precision. The same input must give the same picture.
- A function that draws is called twice at once, with different rows. It reads the state and never changes it.
- How it feels in the hand is set in `motion_tuning.h` and nowhere else.
- Anything wet comes from `wet.c`, never from the artwork.
- If a test looks wrong, say so. Do not bend the code or the test to make it pass. Tests that hold Lēbu's own pixels or feel are listed in `docs/make-it-yours.md`.
- Do not claim a frame rate that was not measured on the device.
- UK English in comments, docs and on the screen.

## Easy to get wrong
- x > 0 is the dog's own left, which is the right of the screen.
- The camera is shared by Blender and the live blocks: 11.6 pixels a unit, focal length 826.7 pixels, centre height 17.9, pitch 6 degrees. Change one side alone and blocks no longer turn into fur in the same place.
- Pictures smaller than 64 x 64, or flat ones, hang the chip's JPEG decoder. `tools/pack.py` refuses the first kind.
- Files under `firmware/tests/golden` are exact frames of the design prototype. Do not make them again to pass a test.
- `design/sprite.txt` and `firmware/components/lebu_core/src/sprite.inc` belong together: edit the first, run `python3 tools/sprite_c.py`.

## The device
Only one program at a time may talk to it. Ask before you install anything on somebody's device, and never run `mosaico.py recover`, erase flash or write eFuses unless they ask for that by name. If it goes quiet after an install, its USB link has probably dropped: ask what the screen shows.

## Making it somebody's own dog
Follow `docs/your-dog-prompt.md`. Photographs live in `my-dog/`, which Git ignores: never commit or upload them.

## Pictures and names
The README's pictures are made by `python3 tools/readme/make.py`. Its catalogue is written by the same script from `tools/readme/catalogue.py`: change it there. The project's name is in `tools/readme/project.json`.
