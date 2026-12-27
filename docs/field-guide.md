# ESP-Mosaico field guide

These are things we learned about the ESP-Mosaico while building ESPgotchi and did not find in its documentation. The page is for people building something of their own, so search it for the message or the symptom you have.

We used an ESP-Mosaico V1.2: ESP32-S31, two cores at up to 320 MHz, 480 × 480 AMOLED, 128 MB of NAND storage. The toolkit is [esp-mosaico-vibe](https://github.com/esp-mosaico/esp-mosaico-vibe) at `9c647e2`, with Raylib Lite Engine 0.1.1, in December 2026. Espressif may have fixed some of this since.

Each entry says how sure we are. *Measured* means we saw or timed it on our one board. *Read* means it comes from source code or documents and we did not try it. *Believed* is our best explanation.

- [Installing and USB](#installing-and-usb)
- [Building](#building)
- [Drawing fast enough](#drawing-fast-enough)
- [Pictures: the JPEG decoder](#pictures-the-jpeg-decoder)
- [Memory and storage](#memory-and-storage)
- [Motion](#motion)
- [Sound, vibration, microphone](#sound-vibration-microphone)
- [Measuring](#measuring)
- [Settings to copy](#settings-to-copy)
- [What we do not know](#what-we-do-not-know)

## Installing and USB

### `outcome_unknown`, `device_timeout … identity validation`, `healthy acceptance was not observed`, or the device has gone from USB
Your app is probably running with a dead USB link. Look at the screen, and if it shows your app, pull the cable out and put it back. *Measured:* this happened after 4 of about 22 installs. Afterwards `iris device-status --json` shows the same `boot_id` and a long `uptime_us`, so the device had not restarted.

You do not need `recover` for this. If you automate installs, have your script ask what the screen shows before it does anything else.

Our app now drops and restores the USB connection by itself when nobody answers for 8 seconds (`device_usb()` in [`device.c`](../firmware/components/lebu_device/device.c)). The fault did not come back in the thirteen installs after that, so we *believe* it helps.

### The same, and the screen is black
The app never drew a first frame, so it never reported itself healthy, and is undone at the next restart. Vibe Mode comes back. *Measured.* The engine counts only frames drawn between `BeginDrawing` and `EndDrawing`: draw there from the first frame, even if you write the pixels yourself through `raylib_lite_raylib_get_framebuffer()`.

The app has 45 seconds to report itself healthy. *Read.*

### Entering Vibe Mode by hand
Hold the **AI** button while switching on. *Read,* from Espressif's `device-modes.md`. The Boot button starts ROM download, and you need it only when `recover` asks for it. When the tools report `firmware_mode: recovery`, the device is in Vibe Mode, which is a normal state.

### An install falls back to Vibe Mode after a while
Something slow ran before the first frame, and the watchdog fired. *Measured* with `mosaico_nand_storage_info()`, which walks every page of every file. The toolkit has already fetched and decoded the core dump: look for `*coredump-decoder*.txt` under your project's `.gateway/state/artifacts`. It names the line.

### The device hangs and needs its power button
Give the app a watchdog that restarts the chip if no picture reaches the panel for 8 seconds: `watch_start()` in [`native_module_main.c`](../firmware/shared/common_components/examples_common/native_module_main.c). In our app it has never had to fire.

### Two commands at once
Only one program at a time may talk to the device. An install and a measurement started together left the measurement with an empty reply. *Measured.* Chain them.

### eFuses
Don't write them. They are set at the factory and cannot be changed back.

## Building

### Mangled ninja paths, `usb_hal_isr.lf … missing`
There is a space in the path. ESP-IDF cannot build there. Copy the project to a folder without one: `sync_copy` in [`tools/dev.sh`](../tools/dev.sh). *Measured.*

### `component 'gen_bmgr_codes' could not be found`
The board's code is generated from its YAML, and only a plain `game build` does that; an install does not. After changing the YAML, delete `components/gen_bmgr_codes`, build, then install. *Measured.*

### The simulator does not compile: `-Wmisleading-indentation`
Apple's clang 21 rejects one line of the pinned engine. Put a wrapper that adds `-Wno-misleading-indentation` first on `PATH`: [`tools/hostcc/cc`](../tools/hostcc/cc). *Measured.*

### Downloads fail with certificate errors
Some Pythons on a Mac have no certificates of their own. `export SSL_CERT_FILE=/etc/ssl/cert.pem REQUESTS_CA_BUNDLE=/etc/ssl/cert.pem`. *Measured.*

### It said "installed", and it was not
We piped the output into `tail`, which hid the exit code. Use `set -o pipefail`.

### It compiles on the desktop and not for the chip
The device build is stricter about signs of pointers, missing initialisers and missing includes, so build for the chip before you plan an install. With `IDF_CCACHE_ENABLE=1` a first build took about 100 seconds and the next ones 40 to 50. *Measured.*

## Drawing fast enough

### Smooth on the desktop, 29.7 pictures a second on the device
A full 480 × 480 frame takes 23 to 34 ms to send, and waiting for the panel rounds that up to two refreshes of 16.8 ms. **Send only what changed.** A 312-pixel square goes at 59.5 a second. *Measured.* The engine sends whole frames: `raylib_lite_example_async_video_damage()` and `submit_strips()` in [`firmware/shared`](../firmware/shared/CHANGES.md) are our changes. The panel wants even edges.

### Tearing
Start each transfer on the panel's TE signal, GPIO43, every 16.78 ms: `te_wait()` in [`mosaico_video.c`](../firmware/shared/boards/esp-mosaico/mosaico_video.c), with `CONFIG_BSP_CO5300_ENABLE_TE=y` and three framebuffers. *Measured.*

### 100 ms loops for no reason
`sinf`, `cosf` and `powf` take about 7 µs a call. *Measured.* Write small approximations ([`vec.h`](../firmware/components/lebu_core/include/vec.h) has ours), and keep `sqrtf`, division and anything `double` out of inner loops.

### What the chip can draw

| | On one core | On two |
|---|---|---|
| 1,489 tumbling, lit cubes | 14.3 ms | 11.9 ms |
| 1,000 three-part hairs, with their physics | 29.0 ms | 21.2 ms |
| a 336 × 416 picture with soft edges, colour and transparency both decoded in hardware | | 11.8 ms |

*Measured,* 300 frames each. The second core adds little here because both cores wait for the same memory.

### Large memory is slow memory
The data cache is 64 KB. *Read.* It helped us to draw a few rows of every layer before moving on to the next rows, and to skip pixels that something solid would cover.

### Logging costs frames
A log line from the drawing task took about 8 ms, and the engine's own statistics page 130 ms. *Measured.* Set `.stats_interval = UINT32_MAX` and keep your numbers in memory.

### Which core?
Measure before you move work between cores. We were sure that decoding was starved on core 0, moved it to core 1, and made things worse, because the real fault was a picture that hung the decoder. We ended up with sending at priority 4 and half the drawing at 3 on core 0, the game at 3, and decoding at 2 on whichever core is free.

## Pictures: the JPEG decoder

### `jpeg-dma2d handle jpeg decode timeout`, or animation that skips near one picture
Some tiles hang the decoder for 100 ms at every try. *Measured* with 16 × 16, and with a 64 × 64 tile of one flat colour. Make every tile larger than 64 × 64 and give it real content, and stop after the second failure, or one bad picture blocks all the others. We did not find out whether the size or the flatness causes it.

### Every frame on time, and the animation still stutters
Count **late pictures**, not only slow frames. A picture that is not decoded when it is due leaves the one before on the screen, and the frame rate stays perfect.

### Every picture is late
The decoder always works on the picture due *now*, finishes a frame later, and the app never shows the result. We had 120 late pictures out of 120 at a steady 29.7 frames a second. *Measured.* Decode what can still be in time, nearest first. When late, show the newest that is ready. It went from 120 of 120 to 15 of 116.

### Transparent pictures
Two JPEGs: one for colour, one grey for transparency. For 336 × 416 they took 3.1 and 1.8 ms. *Measured.* Fill the invisible part with a blur of the edge colours, or the blocks of the JPEG darken your outline. Crop to multiples of 16, not progressive, 4:2:0, data aligned to 64 bytes. The decoder cannot read mapped flash: copy into a buffer from `jpeg_alloc_decoder_mem()` first.

## Memory and storage

### How much PSRAM?
Ours has 32 MB, although Espressif's guide says 16. *Measured:* 31.4 MB written with a pattern and read back. Ask at start-up and size your caches to fit.

### PSRAM vanishes at start-up
The default settings copy the whole app into PSRAM. *Read.* Anything linked into it, artwork above all, is there twice. Give data its own partition and map it: [`partitions.csv`](../firmware/partitions.csv). Everything below `0x200000` belongs to Vibe Mode.

### Internal memory
Scarce, and shared with the screen and USB. We keep more than 100 KB of it free and give it only to what is read row after row.

### `SPI bus already initialized`, `bootstrap NAND quad mode failed`
The engine puts the screen on SPI2, which the storage chip is wired to. Set `spi_port: SPI3_HOST` for the **screen** in `board_peripherals.yaml`, then generate the board's code again. *Measured.*

### `No valid cache_size <= 512 for block=2048`
`CONFIG_LITTLEFS_CACHE_SIZE=2048`, one page of that chip. *Measured.*

### `mosaico.py` has no command for sending files
The app registers the storage (`esp_iris_file_volume_register_deferred`), and its gateway takes a `PUT`: [`tools/push_pack.sh`](../tools/push_pack.sh). 27.6 MB took 89 to 112 seconds. *Measured.*

### `file_busy`
A file that is open cannot be replaced. Send it under another name, and rename it at the next start, before you open anything. Check that the new one opens before it replaces the old.

### Sending slows from 300 KB to 14 KB a second
*Measured,* after about six files of 30 MB. LittleFS never tells the layer below that deleted pages are free, so in the end every write moves old data. Call `mosaico_nand_storage_reclaim()` from a maintenance command with no file open, in a task at idle priority. For us it took 18 minutes. `CONFIG_LITTLEFS_LOOKAHEAD_SIZE=8192` helps too. Before you call an upload stuck, read `committed_bytes` at `/v2/operations` twice, 15 seconds apart.

### Reading back is slow
About 20 ms a picture. *Measured.* Copy what must play at 30 a second into PSRAM first, at low priority. 11 MB took 8.2 seconds.

## Motion

### Shakes that only you can trigger
Record real hands before you tune anything. We tuned on made-up recordings, and the app missed the owner's natural shakes. A buffer for three minutes of raw readings (18,000 of them, 216 KB) showed us why, and one of those recordings became [the test](../firmware/tests/recordings/hand.csv).

### Telling a shake from a tilt
A hard tilt can push as much as a gentle shake, so force alone will not separate them. Divide how fast the device turns by how hard it is pushed. *Measured,* one hand: tilts about 400 degrees a second for each g, shakes up to 160.

### Axes
The sensor's x, y and z are the screen's: right, up, out of the glass, and the gyro's signs agree. *Measured.*

### Drift
The gyro drifted less than half a degree in 95 seconds, once its offset was learnt at rest. *Measured.* It reads .1 degrees a second on a table and about 2 in a steady hand, which tells you when somebody has picked it up.

### Readings go missing
The engine's motion readings pass through its queue of 32 events, without the gyro. We hand them straight to the app: `lebu_device_imu()` in [`board.c`](../firmware/shared/boards/esp-mosaico/board.c).

### Flat on a table
Anything that follows gravity must be tried with the device lying flat, where gravity points into the glass. An upright test on a desktop hides that.

## Sound, vibration, microphone

### Cheap and tinny
Our mixer let through one click every 40 ms, from four samples in a fixed order. With 28 voices, varied pitch and a short echo the same speaker sounded much better, still at 16 kHz. Leave out what is under about 450 Hz: we *believe,* by ear, that the speaker plays little below that.

### Playing and listening at once
The engine opens the audio in one direction. Open the pair yourself, transmit and receive together, with short buffers: [`audio.c`](../firmware/components/lebu_device/audio.c). Then the microphone hears the speaker: ignore it while you play.

### Tinny after hours of use
We saw this once. A restart cured it, and we do not know why.

### The motor never runs: `ledc: Fade service not installed`
Use `ledc_set_duty()` and then `ledc_update_duty()`, not `ledc_set_duty_and_update()`, which needs a service that nothing installs. Each failed try also cost 25 ms. *Measured.* Look the device up once and keep the handle.

## Measuring

- **Measure on the device.** A desktop frame rate tells you nothing about it.
- **A remote call takes about 0.8 s.** The app has to time itself: a row for each thing it can be doing, with frames, mean, worst, frames over the limit, and late pictures. Read the table afterwards. [`rpc.c`](../firmware/components/lebu_device/rpc.c) and [`tools/phases.py`](../tools/phases.py) are ready to copy.
- **Log the slowest frames.** Keep the last twelve slow ones in a ring, each with the time its parts took, and those of the frame before. Ours showed at once that a late frame ran two steps of physics, which made the next one late.
- **Replay recorded motion and touches** through remote calls, and nobody has to hold it.
- **Wait 20 seconds after an install,** or loading in the background spoils the numbers.
- **Run it for thirty minutes** before you call it done, and check that the `boot_id` and the free memory have not changed.
- **Ask a person about colour, tearing, sound and vibration.** A screenshot shows only what the app drew.
- **Mute it while you test,** or it will bark at you all evening.

## Settings to copy

From [`firmware/sdkconfig.defaults`](../firmware/sdkconfig.defaults) and [`sdkconfig.application.defaults`](../firmware/sdkconfig.application.defaults):

```
CONFIG_BSP_CO5300_ENABLE_TE=y             # no tearing
CONFIG_MOSAICO_GAME_FRAMEBUFFER_COUNT=3
CONFIG_MOSAICO_NAND_STORAGE_ENABLE=y      # the 128 MB, with the screen on SPI3
CONFIG_LITTLEFS_CACHE_SIZE=2048
CONFIG_LITTLEFS_LOOKAHEAD_SIZE=8192
CONFIG_ESP_IRIS_LOG_RING_BYTES=16384      # or a start-up error scrolls away
CONFIG_ESP_IRIS_HEALTH_TIMEOUT_MS=45000
```

## What we do not know

- Why USB does not come back after some installs.
- Anything about the modules. The app has places for what the interaction module senses (`lebu_input_t` in [`lebu.h`](../firmware/components/lebu_core/include/lebu.h)), but no module has been plugged in.
- Wi-Fi and pairing, which we did not use.
- How long the 65 mAh battery lasts, because we worked on USB power.
- The chip's scale, rotate and blend hardware (PPA), which we did not need.

If you know one of these, or find something here that is wrong, please [open an issue](../../../issues): say what you measured, and on which board version.
