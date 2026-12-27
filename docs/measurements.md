# Measurements on the device

The raw record, in the order it was taken. The last table is how the app runs now. "Late" counts pictures that were not decoded when they were due. A "floor" is the frame rate a moment must not fall under.

ESP-Mosaico V1.2, ESP32-S31 at 320 MHz, 32 MB PSRAM. All numbers are from the device, through `tools/bench.py` and `tools/device_check.py`.

## What the chip can draw (25 Dec 2026, 300 frames a case)
| Case | Drawing, mean / 95% / worst | Notes |
|---|---|---|
| Send a full 480x480 frame | 23 to 34 ms | tear-free timing rounds it to two panel refreshes (16.8 ms each), so 29.7 fps |
| Picture, 336x416: decode colour 3.1 ms, transparency 1.8 ms, composite 5.3 ms | 11.8 / 12.1 / 13.3 ms | hardware JPEG, two cores compositing |
| 1,489 tumbling blocks, one core | 14.3 / 16.9 / 18.9 ms | |
| 1,489 tumbling blocks, two cores | 11.9 / 13.7 / 14.3 ms | |
| 1,000 strands of three segments, one core | 29.0 / 29.3 / 30.7 ms | |
| 1,000 strands, two cores | 21.2 / 21.5 / 22.6 ms | physics 11 ms of it |

Every case fits a 33 ms frame, so nothing was cut back: full block count, three hair segments, full resolution.

## First full demo loop (25 Dec 2026, 23:05, interim artwork)
Measured by the app itself over one 66 s demo loop: every interval between frames that reached the panel. Before the last two speed-ups (brushing, floor glow).

| Phase | Frames | fps | Floor | Worst frame | Over 60 ms |
|---|---|---|---|---|---|
| pixel | 275 | 59.6 | 30 | 17.2 ms | 0 |
| spill | 208 | 41.3 | 25 | 34.4 ms | 0 |
| swirl into blocks | 85 | 30.2 | 25 | 34.7 ms | 0 |
| blocks tumbling | 397 | 37.4 | 25 | 35.8 ms | 0 |
| blocks to fur | 103 | 36.9 | 25 | 35.0 ms | 0 |
| fur, including stroking | 780 | 30.7 | 30 / 25 | 85.7 ms | 7 |
| push | 30 | 35.8 | 25 | 34.1 ms | 0 |
| fur to blocks | 10 | 35.0 | 25 | 33.7 ms | 0 |
| twelve moves | 555 | 29.8 to 40.3 | 25 | 50.5 ms | 0 |

What it took: skip drawing whatever her solid body will cover; draw the layers a few rows at a time so they stay in the cache; our own sine; nothing logged from the game task. No fallback was needed.

## Hero version (26 Dec 2026, final core artwork)
One 66 s demo loop, `python3 tools/phases.py 66`. "Late" counts frames whose picture was not decoded in time, so the one before it stayed up.

| Phase | Frames | fps | Floor | Worst frame | Over 60 ms | Late |
|---|---|---|---|---|---|---|
| pixel | 272 | 59.5 | 30 | 17.1 ms | 0 | 0 |
| spill | 392 | 42.7 | 25 | 36.9 ms | 0 | 0 |
| assemble | 42 | 29.8 | 25 | 35.2 ms | 0 | 0 |
| blocks | 263 | 38.6 | 25 | 34.9 ms | 0 | 0 |
| reveal | 119 | 42.1 | 25 | 33.8 ms | 0 | 0 |
| fur | 715 | 35.9 | 30 | 36.4 ms | 0 | 20 |
| stroke | 193 | 31.8 | 25 | 52.0 ms | 0 | 1 |
| push | 34 | 39.7 | 25 | 33.8 ms | 0 | 0 |
| to_blocks | 12 | 37.6 | 25 | 34.4 ms | 0 | 0 |
| tilt | 55 | 31.4 | 25 | 35.7 ms | 0 | 0 |
| earl | 10 | 37.0 | 25 | 33.7 ms | 0 | 0 |
| sneeze | 35 | 38.6 | 25 | 34.8 ms | 0 | 0 |
| treat | 25 | 31.7 | 25 | 34.3 ms | 0 | 0 |
| paw | 49 | 41.0 | 25 | 33.9 ms | 0 | 2 |
| spin | 67 | 41.9 | 25 | 34.3 ms | 0 | 0 |
| lie | 60 | 34.0 | 25 | 34.4 ms | 0 | 0 |
| flop | 80 | 31.1 | 25 | 35.5 ms | 0 | 3 |
| rub | 89 | 29.7 | 25 | 34.4 ms | 0 | 3 |
| curl | 127 | 39.9 | 25 | 33.8 ms | 0 | 9 |

- No gaps in the sound. 975 pictures decoded, 7.8 ms each on average.
- Every move on its own, `tools/device_check.py OUT moves`: 31.9 to 42.0 fps, worst frame 35.9 ms, none late.
- 30-minute loop, `tools/device_check.py OUT demo 30`: 85 samples, lowest 20 s average 30.9 fps, worst frame 52.6 ms, same boot throughout, no crash. Free internal memory 223,655 to 223,523 bytes; PSRAM unchanged.
- What it took after the first loop: real content in the blank frames of head moves (the decoder hung on them for 100 ms at a time), looking ahead under a hand (65 late frames to 1), and a cheaper melt between pictures (one 67.5 ms frame in the flop, now 35.5).

## Larger pack, 30 minutes (26 Dec 2026)
Demo mode on loop with the larger pack read from the storage chip, `tools/device_check.py OUT demo 30`, then `tools/phases.py`. Artwork from before the last change to her looks.

- Same boot throughout, no crash. 84 samples: lowest 20 s average 30.7 fps. Free internal memory 113,379 bytes and PSRAM 2,157,600 at the start and at the end. No gaps in the sound.
- **Not quite met: "no frame over 60 ms".** About 70,000 frames, 18 over: 13 of 21,429 in fur (worst 103.5 ms), 3 of 5,262 while stroking (67.8 ms), 2 of 968 in the push (117.6 ms). Every phase met its frame rate. Some of these are from before the 30 minutes, when remote commands started the demo; two of the 20 s samples inside it had one, 66 and 68 ms. In one single loop just before, none.
- Late pictures: 2,429 of 21,429 frames in fur while turning, 251 in the curl. She holds the picture before, so it shows as a coarser turn and not as a jump.

## Lēbu at the glass, first install (26 Dec 2026, 18:00)
New look, all new moments, artwork of 19.1 MB on the storage chip with the first lick (30 pictures). One demo of 100 s, `python3 tools/phases.py 100`. Every phase met its floor and no frame was over 60 ms.

| Phase | fps | Floor | Worst ms | Draw ms | Late |
|---|---|---|---|---|---|
| fur / turning | 41.8 / 31.9 | 30 | 35.8 | 16.5 / 18.6 | 44 / 9 |
| stroke | 36.1 | 25 | 34.8 | 20.4 | 0 |
| come | 45.1 | 25 | 36.9 | 13.3 | 0 |
| sniff | 29.8 | 25 | 33.9 | 17.4 | 0 |
| lick | 29.4 | 25 | 50.2 | 27.8 | 0 |
| look, through the spit | 25.0 | 25 | 50.8 | 36.0 | 3 |
| back | 29.2 | 25 | 49.7 | 33.1 | 0 |
| skid / peek / climb | 29.8 | 25 | 34.1 | 29.2 / 16.5 / 14.5 | 8 / 0 / 1 |
| dangle, all of her turned to any angle | 29.8 | 25 | 34.9 | 27.4 | 3 |
| wet glass, she sits | 35.0 | 25 | 50.1 | 23.1 | 24 |
| mood | 32.8 | 30 | 35.8 | 17.7 | 17 |

- On its own in `tools/device_check.py OUT glass`, `look` once gave 24.8: a miss, and the reason for the work that followed.
- Memory: 337 pages of 32 KB for artwork, filled in 8.2 s (11 MB). The row buffer of the wet glass is in internal memory. 107 KB internal and 1.58 MB PSRAM free.
- Size of the cache of decoded pictures, late pictures in a demo: 14 MB and 10 MB alike; at 8 MB the dangle had 99 late of 121. It is 10 MB from now on, which gives artwork 4 MB more.
- New artwork goes over the cable as `next.pak`, 19 MB in about 55 s, and is swapped in at the next start.

## Second and third install (26 Dec 2026, 19:45 and 20:55)
The full artwork at the glass, 60-picture lick, 33 MB and then 28 MB. Every phase met its floor and no frame was over 60 ms, and yet `look` had **119 of 119 and then 120 of 120 late pictures**: she stood quite still while the frame rate was a perfect 29.7. Keeping every close-up in memory did not cure it. The decoder always worked on the picture due at that moment; it was ready a frame later and never shown.

## Fourth install (26 Dec 2026, 22:11)
Nearest picture first, the newest ready one shown, the look on twos; flying slime made by the engine; no glow when the blocks bounce. `python3 tools/phases.py 200`, two demo loops, sound off.

| Phase | fps | Floor | Worst ms | Draw ms | Late before | Late now |
|---|---|---|---|---|---|---|
| fur | 40.1 | 30 | 35.6 | 15.9 | 257 of 1509 | 220 of 1437 |
| stroke | 34.1 | 25 | 51.5 | 20.3 | 27 | 15 of 478 |
| blocks, with chips | 50.4 | 25 | 36.2 | 17.0 | 0 | 0 |
| come / sniff | 45.7 / 29.7 | 25 | 38.7 | 13.2 / 13.5 | 0 | 0 |
| lick, with five gobs in the air | 29.4 | 25 | 50.3 | 22.9 | 35 of 118 | 33 of 118 |
| look, through the slime | 29.2 | 25 | 50.5 | 29.9 | **120 of 120** | **15 of 116** |
| back | 29.9 | 25 | 34.6 | 27.3 | 64 of 75 | 0 |
| skid / peek / climb | 29.8 | 25 | 36.0 | 22.2 / 14.7 / 12.9 | 5 / 0 / 3 | 0 / 0 / 1 |
| dangle | 29.8 | 25 | 35.1 | 25.7 | 0 | 0 |
| paw / spin / curl | 52 / 52 / 45 | 25 | 34 | 14 | 26 / 17 / 20 | 0 |
| mood | 39.5 | 30 | 35.1 | 18.3 | 42 | 23 of 754 |

- No frame over 60 ms, no gap in the sound, no crash. 105,775 bytes internal and 1.07 MB PSRAM free. All close-ups in memory 12 s after the start.
- A late picture now shows as the newest one that is ready, not as a standstill.
- **Uploads had slowed to 14 KB a second** (28 MB in 34 minutes, against 300 KB/s that afternoon): deleted artwork was never given back to the chip. The cure is the remote command `reclaim`: `python3 tools/rpc.py 6 reclaim`, then wait for the restart.

## After a test by hand (27 Dec 2026, 00:58)
**The test by hand first** (26 Dec, 22:29 to 23:49, the build before this one): over 80 minutes on one start with no crash. In the first 31 minutes 92,071 frames, three over 60 ms: one while stroking (67.5 ms), two in the lick (67.5 ms).

The stroke's slow frame came from the hair: 3,591 live hair segments (1,197 hairs) cost 8 ms a tick on one core, and a late frame ran two ticks. Now they move once a frame, on both cores.

| Slowest frames of a stroke, us | tick | prepare | top half | bottom half |
|---|---|---|---|---|
| before, frames of 50 to 67 ms | 16,936 | 6,193 | 22,726 | 18,273 |

`python3 tools/phases.py 270`, three demo loops, sound off. No frame over 55 ms, no gap in the sound.

| Phase | fps | Floor | Worst ms | Draw ms | Late |
|---|---|---|---|---|---|
| fur | 42.2 | 30 | 35.6 | 15.4 | 224 of 2150 |
| stroke | 37.2 | 25 | 50.3 | 22.0 | 24 of 570 |
| spill | 42.5 | 25 | 37.1 | 13.5 | 0 of 796 |
| assemble | 40.2 | 25 | 35.9 | 20.1 | 0 of 357 |
| blocks | 47.0 | 25 | 35.1 | 17.9 | 0 of 308 |
| come | 31.7 | 25 | 35.4 | 13.3 | 0 of 114 |
| sniff | 29.7 | 25 | 34.0 | 13.7 | 0 of 54 |
| lick | 29.3 | 25 | 50.6 | 23.4 | 50 of 179 |
| look | 29.6 | 25 | 50.1 | 30.1 | 51 of 175 |
| back | 29.9 | 25 | 34.8 | 26.4 | 0 of 114 |
| skid | 29.9 | 25 | 35.8 | 18.9 | 0 of 36 |
| peek | 30.6 | 25 | 34.9 | 12.1 | 0 of 208 |
| dangle | 29.7 | 25 | 36.2 | 26.7 | 0 of 360 |
| climb | 45.9 | 25 | 34.3 | 13.5 | 2 of 116 |
| wet | 38.7 | 25 | 34.6 | 15.0 | 35 of 1037 |
| mood | 40.1 | 30 | 35.0 | 18.4 | 36 of 1057 |

- New artwork: 27.6 MB sent in 112 s after `reclaim`, against 34 minutes before it. `reclaim` took 18 minutes and ended in a watchdog restart instead of its own; nothing was lost.
- 105 KB internal and 1.05 MB PSRAM free.

**30 minutes**, `tools/device_check.py OUT demo 30`, 01:01 to 01:31, then `tools/phases.py`: same boot, no crash; 71,999 frames, none over 60 ms, worst 50.9 ms; free memory 105,067 bytes internal and 1,051,204 PSRAM in every sample; no gap in the sound.

**The same again on the final build** (her claws hold the frame where it is really drawn), 01:43 to 02:13: same boot, no crash; 72,094 frames, none over 60 ms, worst 50.8 ms; the same free memory in every sample; no gap in the sound.

## The final build (27 Dec 2026)
One paw always holds the frame, no two pictures of her melted together, 35 pictures corrected. 27.6 MB of artwork sent in 89 s.

- `tools/device_check.py OUT demo 30`, 05:50 to 06:20, sound off: same boot, no crash, the demo never interrupted; 72,135 frames in 33 kinds of moment, none over 60 ms, worst 50.8 ms; no gap in the sound.
- The look through the slime: 142 of 1,159 pictures late. The dangle: 29.8 frames a second, drawn in 25.5 ms.
- An earlier try, 05:14 to 05:44, does not count: something moved or touched her after 17 minutes, which ends the demo, and she hung upside down for the rest. No crash and no slow frame there either. The check now says when that happens and starts the demo again.

## Shaking, sound and looking at you: 30 minutes (27 Dec 2026, 12:03 to 12:33, sound off)
Demo mode, never interrupted: 73,729 frames, 0 over 60 ms, worst 53.0 ms, no sound gaps, 0 crashes. Free memory 99,047 internal and 1,072,784 PSRAM at the first reading and at the last.

| Phase | Frames | fps | Floor | Worst ms | Over 60 ms | Late pictures |
|---|---|---|---|---|---|---|
| pixel | 4202 | 59.6 | 30 | 17.5 | 0 | 0 |
| spill | 5521 | 42.5 | 25 | 36.3 | 0 | 0 |
| assemble | 2603 | 44.9 | 25 | 37.2 | 0 | 0 |
| blocks | 3922 | 48.3 | 25 | 37.2 | 0 | 0 |
| reveal | 2529 | 44.8 | 25 | 34.6 | 0 | 0 |
| fur | 14415 | 43.0 | 30 | 35.9 | 0 | 1500 |
| fur_tilt | 12 | 35.8 | 30 | 33.8 | 0 | 2 |
| stroke | 3923 | 37.1 | 25 | 50.8 | 0 | 157 |
| push | 663 | 38.7 | 25 | 33.9 | 0 | 0 |
| to_blocks | 191 | 31.2 | 25 | 53.0 | 0 | 0 |
| tilt | 737 | 34.5 | 25 | 35.0 | 0 | 49 |
| earl | 294 | 42.8 | 25 | 34.4 | 0 | 0 |
| earr | 269 | 42.8 | 25 | 34.6 | 0 | 0 |
| sneeze | 740 | 41.3 | 25 | 34.7 | 0 | 48 |
| treat | 580 | 37.2 | 25 | 36.7 | 0 | 0 |
| glance | 160 | 39.8 | 25 | 34.5 | 0 | 0 |
| paw | 1259 | 52.7 | 25 | 33.8 | 0 | 0 |
| spin | 1680 | 52.6 | 25 | 34.2 | 0 | 18 |
| flop | 1723 | 33.5 | 25 | 50.2 | 0 | 6 |
| rub | 1419 | 29.7 | 25 | 34.4 | 0 | 20 |
| curl | 2846 | 44.7 | 25 | 33.9 | 0 | 0 |
| shake | 863 | 39.6 | 25 | 36.4 | 0 | 0 |
| come | 797 | 33.6 | 25 | 35.6 | 0 | 0 |
| sniff | 359 | 29.7 | 25 | 34.1 | 0 | 0 |
| lick | 1178 | 29.3 | 25 | 51.1 | 0 | 366 |
| look | 1151 | 28.9 | 25 | 50.9 | 0 | 128 |
| back | 754 | 29.9 | 25 | 34.9 | 0 | 0 |
| skid | 239 | 29.8 | 25 | 35.9 | 0 | 0 |
| peek | 1272 | 30.4 | 25 | 34.1 | 0 | 33 |
| dangle | 2433 | 29.7 | 25 | 36.3 | 0 | 0 |
| climb | 491 | 42.2 | 25 | 34.6 | 0 | 15 |
| wet | 6947 | 38.7 | 25 | 35.3 | 0 | 254 |
| mood | 7557 | 40.1 | 30 | 35.1 | 0 | 242 |

The recorded shakes and quick tilts of a real hand, replayed on the device, ran at 42 to 51 frames a second with none over 60 ms.
