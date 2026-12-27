# Run it

- [Without the device](#without-the-device): a film of the real code, about ten seconds after you have cloned it
- [On an ESP-Mosaico](#on-an-esp-mosaico): five steps
- [What to try](#what-to-try): every gesture
- [Other boards](#other-boards): what a port would need
- [When it goes wrong](#when-it-goes-wrong)

## Without the device

You can run the app on a computer and watch a film of it. A small program plays a script of shakes and touches to the same C code that runs on the device, and records what it draws and the sounds it makes.

You need a Mac or Linux computer, Git, a C compiler and ffmpeg.

| | |
|---|---|
| Mac | `xcode-select --install`, then `brew install ffmpeg` ([Homebrew](https://brew.sh)) |
| Debian or Ubuntu | `sudo apt install build-essential ffmpeg` |

```bash
git clone https://github.com/yungbose/ESPgotchi.git
cd ESPgotchi
tools/preview.sh
```

It prints what she is doing as it goes, and then the path of the film: `build/preview/heard.mp4`, 16 seconds, with sound. `preview.mp4` beside it is the same without sound. It uses `art/starter.pak`, a smaller set of artwork that comes with the repository. The starter leaves out the close-ups, the hanging and a few moves, and its pictures are a little rougher.

To play a script of your own, give it a pack, a folder and the script:

```bash
tools/preview.sh art/starter.pak build/stroke < tools/readme/films/stroke.txt
```

A script is a list of times and commands. This one starts her furry, strokes her, tips the device and takes a picture:

```
0   state 3
0.5 touch 165 180
0.6 drag 310 300 0.8
1.5 up
2.0 roll 40 0.5
2.8 shot tipped
3.0 end
```

`shot` needs Python with numpy and Pillow. All the commands are at the top of [`tools/preview.c`](../tools/preview.c), and there are more scripts in [`tools/films`](../tools/films) and [`tools/readme/films`](../tools/readme/films). Those that use `visit`, or roll past a corner, need the full pack.

To draw the device around the film, as on the front page, you need Python with numpy and Pillow:

```bash
python3 -m venv .venv && . .venv/bin/activate && pip install -r requirements.txt
python3 tools/film.py build/preview build/preview/in-a-hand.mp4
```

There are 28 tests, which run with address and undefined-behaviour checks. They need CMake as well as the Python above (`brew install cmake`, or `sudo apt install cmake`), and take about a minute the first time:

```bash
tools/test.sh
```

We wrote these steps on a Mac. The repository's [checks](../.github/workflows/pr.yml) run them on Ubuntu.

## On an ESP-Mosaico

Measured on board V1.2. You need a Mac or Linux, Python 3.10 or later, Git, `zsh`, `rsync`, a USB-C cable that carries data, and about 8 GB of disk.

### 1. Espressif's toolkit

```bash
mkdir -p ~/esp && cd ~/esp
git clone https://github.com/esp-mosaico/esp-mosaico-vibe.git
cd esp-mosaico-vibe
git checkout 9c647e224a7afd3c61de50a2c947eb2331ea1395
git submodule update --init submodule/esp-mosaico-utils submodule/esp-mosaico-bsp
python3 -m pip install Pillow numpy
python3 mosaico.py game prepare
```

The `git checkout` is the version this app was built with. Newer ones may work, and may pin a newer engine: then `firmware/CMakeLists.txt` has to point at it. `game prepare` downloads that engine.

### 2. ESP-IDF, at the commit the toolkit pins

The toolkit needs this exact commit, so a released version of ESP-IDF will not work.

```bash
cd ~/esp
git clone https://github.com/espressif/esp-idf.git esp-idf-mosaico
cd esp-idf-mosaico
git checkout 7b9cc1ac79f865983f59bb8ff3ff43eb74ff1dbe
git submodule update --init --recursive
./install.sh esp32s31
```

If Python cannot download anything because of certificates, which happens with some Pythons on a Mac: `export SSL_CERT_FILE=/etc/ssl/cert.pem REQUESTS_CA_BUNDLE=/etc/ssl/cert.pem`, and again.

### 3. The artwork

Two files, from the [releases page](../../../releases/latest). Put them in `build/` in this repository.

| File | What it is | Where it goes |
|---|---|---|
| `lebu-core.pak`, 11 MB | everything but the close-ups and the hanging, and all the sounds | in with the app |
| `lebu-full.pak`, 28 MB | more pictures, smoother moves, the lick, hanging on | on the storage chip, sent once |

```bash
cd ESPgotchi/build
shasum -a 256 lebu-*.pak
# e218fb2896a7def87f6f90c3b86039b2bf134096a658fa8452a716d54165e589  lebu-core.pak
# 23f5ab592d2dd6064d0b30d864643bc3c05860a6a57ee9f80a19d9aab6b0683a  lebu-full.pak
```

The first file is enough to play with her. The second adds the licking and the hanging.

### 4. Build and install

This replaces the app that is on the device. Vibe Mode, Espressif's own installer, stays.

```bash
. ~/esp/esp-idf-mosaico/export.sh
cd ESPgotchi
tools/dev.sh build        # the first takes a few minutes
tools/dev.sh install
tools/dev.sh status       # project_name: espgotchi, crash_count: 0
```

A device that is new, or has never had an app from this toolkit, may first need Espressif's `mosaico.py recover`. It rewrites the base firmware: read [their page on it](https://github.com/esp-mosaico/esp-mosaico-vibe/blob/main/docs/device-modes.md) before you do.

### 5. The full artwork

With the app running and the cable in:

```bash
tools/dev.sh push build/lebu-full.pak
tools/dev.sh m iris restart --project ~/esp/lebu-build/firmware
```

It takes a minute or two. The app checks the file at its next start and swaps it in only if it opens. Give it about 20 seconds after that to read the close-ups into memory.

### Settings

`tools/dev.sh` and the Python tools read these from the environment. All are optional.

| Setting | Without it | What it is |
|---|---|---|
| `MOSAICO_WORKSPACE` | `~/esp/esp-mosaico-vibe` | your copy of Espressif's toolkit |
| `IDF_PATH` | `~/esp/esp-idf-mosaico` | ESP-IDF, at the pinned commit. `export.sh` sets it |
| `LEBU_BUILD` | `~/esp/lebu-build` | where the firmware is built. ESP-IDF cannot build in a path with a space in it, so it is a copy |
| `LEBU_PAK` | `build/lebu-core.pak` | the pack that goes in with the app |

`tools/dev.sh` with nothing after it lists what it can do. `tools/dev.sh code` installs without the artwork, which is much quicker when only code has changed.

## What to try

While she is in the LCD, shake her to get her out, tap the bone to feed her, or tap the moon to send her to sleep.

While she is in pieces, tilt her about for as long as you like. Hold still for a second and a half and she pulls herself together, or keep shaking and she does it faster.

When she is furry:

| You | She |
|---|---|
| stroke her | leans into your hand; tail, hearts |
| rub her chest or belly | flops on her back; keep rubbing |
| tap her nose, an ear, a paw | sneezes, flicks it, gives it to you |
| tap her tail twice | spins |
| tap twice beside her | catches a treat |
| swipe down beside her | curls up and sleeps. A touch, a jolt or a voice wakes her |
| hold a finger still at the very top of the screen | comes to the glass and licks it. Wipe it off, and she does it once more |
| speak | tilts her head. Any clear voice will do, not only her name |
| tip the device, or turn it over | slides to the edge; hangs on |
| turn the screen away from you | keeps her eyes on you |
| shake her | falls apart, and is thrown about for as long as you shake |
| press and hold on her | goes back into the LCD |

A short press of the AI button puts her back in the LCD. If you hold it for two seconds she goes through all her tricks by herself, and repeats them until you touch her.

## Other boards

ESPgotchi runs only on the ESP-Mosaico so far, and we do not know of anyone who has tried another board. If you would like to, this is what it involves.

You can keep [`lebu_core`](../firmware/components/lebu_core), which holds the dog, her physics, the drawing and the mixing of the sound. It is plain C with no hardware in it, and the desktop preview runs the same files.

You would rewrite [`lebu_device`](../firmware/components/lebu_device) (motion, second core, decoder, sound, vibration, storage), [`lebu_app`](../firmware/components/lebu_app) (joins it to the screen and the touch), and [`firmware/shared`](../firmware/shared), Espressif's board support for the Mosaico.

The core needs this from a board:

| | How much | Where that comes from |
|---|---|---|
| Screen | 480 × 480, 16-bit colour. The size is written into the core in many places: the LCD, the glass, the touch zones, the edge she hangs from, the slime, and every rendered picture. On a larger screen, put her in the middle. On a smaller one, draw at 480 and shrink | the code |
| Memory for pictures | 10 MB on the Mosaico. On a desktop, the core pack still played well with 3 MB and fell apart at 1. The full pack wanted 8, and on the Mosaico it has 11 MB more to keep its files at hand, because the storage chip is slow | measured; 3, 1 and 8 only on a desktop, where decoding takes no time |
| Memory besides | 3.2 MB for everything else in the core, and 1.4 MB for three frames | counted on a desktop |
| Artwork | 4.7 MB for the starter, which has no sounds; 10.8 MB for the core pack; 27.6 MB more for the full one, which needs storage of its own | the files |
| A JPEG decoder | a picture of 336 × 416 took 3.1 ms for colour and 1.8 ms for transparency. She plays 20 pictures a second from the core pack and 30 from the full one | measured on the device |
| Two cores | not required: `both` in [`lebu.h`](../firmware/components/lebu_core/include/lebu.h) may be left out, and the work is done in turn. On the Mosaico 1,489 cubes took 11.9 ms on two cores and 14.3 on one | measured on the device |
| Motion | acceleration and turning speed, 100 times a second. Without the turning speed she cannot tell a shake from a tilt | the code |
| Touch, speaker, microphone, vibration | touch for stroking, feeding and the rest. She can do without the others | the code |

We compared these chips. The middle column is Espressif's data, and the last is our estimate, which nobody has tested.

| Chip | Espressif says | We would guess |
|---|---|---|
| ESP32-S31, the Mosaico's | two cores at 320 MHz, JPEG in hardware | it works |
| [ESP32-P4](https://www.espressif.com/en/products/socs/esp32-p4) | two cores at up to 400 MHz, JPEG in hardware, 16 or 32 MB of PSRAM in the package | the best candidate. With 32 MB there is room for all of her. ESP-IDF drives its decoder through the same calls that `device_jpeg()` makes |
| [ESP32-S3](https://www.espressif.com/en/products/socs/esp32-s3) | two cores at 240 MHz, no JPEG hardware, up to 16 MB of PSRAM | the pixels and the blocks, perhaps. Not the fur as it is: [Espressif's software decoder](https://github.com/espressif/esp-adf-libs/tree/master/esp_new_jpeg) does 36 pictures a second at 480 × 320, about 28 ms each, before the transparency and before anything is drawn. The engine used here comes with board support for the ESP32-S3-BOX-3, whose screen is 320 × 240 |
| ESP32, S2, C3, C5, C6, H2 | one core or an older one, no JPEG hardware, little or no PSRAM | no |

To start:

1. Get the [preview](#without-the-device) running, so that you know how she should look.
2. Read [`lebu_device.h`](../firmware/components/lebu_device/include/lebu_device.h). With [`lebu_sound.h`](../firmware/components/lebu_device/include/lebu_sound.h) it is the list of what you have to write, on two short pages. `lebu_app.c` shows how it is called.
3. Begin with the pixel dog: a screen, `lebu_create()` with `art/starter.pak`, `lebu_tick()`, `lebu_draw()`. Then motion, and the blocks. Fur last.
4. Before you go far, measure. [`lebu_bench`](../firmware/components/lebu_bench) draws the cubes, hairs and pictures behind the numbers in [measurements.md](measurements.md).

If you try, [open an issue](../../../issues) and tell us how far you got and what frame rate you measured.

## When it goes wrong

| You see | It is probably | Do |
|---|---|---|
| `outcome_unknown`, `device_timeout`, or no device after an install, but the screen is alive | the USB link, which sometimes does not come back. The app is fine | pull the cable out and put it back |
| the same, and the screen is black | the app never drew a picture and will be undone | switch it off and on; it returns to Vibe Mode by itself. Or hold the **AI** button while switching on |
| `dev: there is no core pack` | the artwork is not in `build/` | step 3 |
| `component 'gen_bmgr_codes' could not be found` | the board's settings have not been generated | `tools/dev.sh build`, then install |
| she never comes to the glass | the full pack is not there, or is still loading | `tools/dev.sh log` should say `using /nand/lebu.pak` |
| `preview: cc is missing` | no C compiler | see [what you need](#without-the-device) |

The [field guide](field-guide.md) lists more problems, for any app on this device.
