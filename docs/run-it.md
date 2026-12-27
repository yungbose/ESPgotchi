# Run it

- [Without the device](#without-the-device): a film of the real code, about ten seconds after you have cloned it
- [On an ESP-Mosaico](#on-an-esp-mosaico): from a bare computer to a dog on your desk
- [What to try](#what-to-try): every gesture
- [When it goes wrong](#when-it-goes-wrong)

## Without the device

The app's core is plain C with no hardware in it. A small program feeds it motion, touches and a script, and films what it draws.

**You need** a Mac or Linux, Git, a C compiler and ffmpeg.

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

**Your own script.** Give a pack, a folder and a script:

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

**With the device drawn round it,** as on the front page. This needs Python with numpy and Pillow:

```bash
python3 -m venv .venv && . .venv/bin/activate && pip install -r requirements.txt
python3 tools/film.py build/preview build/preview/in-a-hand.mp4
```

**The tests.** 28 of them, with address and undefined-behaviour checks. They need CMake as well as the Python above (`brew install cmake`, or `sudo apt install cmake`), and take about a minute the first time:

```bash
tools/test.sh
```

Tried on a Mac. The same steps run on Ubuntu in this repository's [checks](../.github/workflows/pr.yml).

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

A released version will not do.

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

She is complete with the first alone. The second gives her the glass and the edge.

### 4. Build and install

Your app replaces the one that is on the device. Vibe Mode, Espressif's own installer, stays.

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

**In the LCD:** shake her. Tap the bone to feed her, the moon to send her to sleep.

**Loose blocks:** tilt as long as you like. Hold still for a second and a half and she gathers, or keep shaking and she snaps together.

**Furry:**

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

**The AI button:** a short press puts her back in the LCD. Hold it for two seconds and she runs through everything by herself, over and over, until you touch her.

## When it goes wrong

| You see | It is probably | Do |
|---|---|---|
| `outcome_unknown`, `device_timeout`, or no device after an install, but the screen is alive | the USB link, which sometimes does not come back. The app is fine | pull the cable out and put it back |
| the same, and the screen is black | the app never drew a picture and will be undone | switch it off and on; it returns to Vibe Mode by itself. Or hold the **AI** button while switching on |
| `dev: there is no core pack` | the artwork is not in `build/` | step 3 |
| `component 'gen_bmgr_codes' could not be found` | the board's settings have not been generated | `tools/dev.sh build`, then install |
| she never comes to the glass | the full pack is not there, or is still loading | `tools/dev.sh log` should say `using /nand/lebu.pak` |
| `preview: cc is missing` | no C compiler | see [what you need](#without-the-device) |

More, for any app on this device: the [field guide](field-guide.md).
