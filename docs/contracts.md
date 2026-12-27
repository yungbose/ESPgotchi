# Contracts between the parts

For people changing the engine or making packs of their own. The guides are gentler: [how it works](how-it-works.md), [make it yours](make-it-yours.md).

The headers in `firmware/components/lebu_core/include/` are the interfaces. This file holds what a header cannot.

## Rules for lebu_core
- Plain C11 and `math.h`. No ESP, engine, operating system or file headers. No `malloc`: the caller gives memory (`*_size` then `*_init`).
- Single precision only (`sinf`, `1.f`); the chip has no double-precision unit. No `printf`.
- Deterministic: every random choice comes from a seed held in the struct (xorshift32), never `rand()`.
- `s->y0..s->y1` is the band a draw call may write. The device calls each draw function twice at the same time, once per core, with different bands. A draw function therefore only reads its state. Work that changes state goes in `*_step`, `*_prepare` or `*_add`.
- dt is 1/60 s in normal use; anything up to 1/20 s must stay stable.
- The prototype's constants are right. Port them. Where the prototype steps at 60 Hz with a fixed factor (`glow*=.88`, `pop*=.9`), keep the factor per 1/60 s.

## Coordinates
- Model units: x to her own left (right of the screen), y up, z to the viewer. 11.6 px per unit, height 17.9 at mid-screen.
- Pixel space: origin at mid-screen, +y up. `model_px()` then `cam_matrix(yaw, pitch)` then `project()` gives the screen.
- Tilt x > 0 turns the camera to yaw = -24 * tilt.x. Tilt y changes pitch to 6 + 8 * tilt.y degrees, for blocks as well as fur (the prototype kept 6), so nodding the device already moves her while she is made of blocks. Loose pixels keep pitch 6.
- Blender's `body:<yaw>` picture and `cam_matrix(yaw, 6)` show the same view.

## Pack file `lebu.pak`, little-endian
| Offset | Field |
|---|---|
| 0 | `LEBU` |
| 4 | u32 version, 1 |
| 8 | u32 entry count |
| 12 | u32 whole size in bytes |
| 16 | u32 CRC-32 (zlib) of everything from byte 32 |
| 20 | 12 bytes of zero |
| 32 | entries, 112 bytes each, sorted by name (byte order) |

Entry: name `char[24]` zero-padded; `i16 x, y, w, h`; `u32 rgb_off, rgb_n, alpha_off, alpha_n`; `i16 joints[30]`; `u8 flags`; `u8 has_joints`; 2 bytes of zero. (24+8+16+60+4 = 112.) Data starts are 64-byte aligned from the file start.

Names, yaw and pitch written as signed integers without a plus sign:
| Name | Meaning |
|---|---|
| `body/<yaw>/<pitch>` | yaw -24..24 in steps of 2, pitch -1, 0, 1 meaning 6 - 8, 6, 6 + 8 degrees. No tail in the picture |
| `tail/<wag>/<yaw>` | wag -24..24 in steps of 8, yaw -24..24 in steps of 6, pitch 6 |
| `lean/<side>/<height>` | side -4..4 where 4 is the prototype's 1.0, height -1..1, from the front, eyes closed |
| `clip/<move>/<frame>` | frames from 0. Moves: `tilt` `earl` `earr` `sneeze` `treat` `glance` `paw` `spin` `lie` `flop` `rub` `curl` |
| `hold/<pose>/<yaw>` | pose `lie` `back` `curl`, yaw -24..24 in steps of 6 |
| `blink/<yaw>/<n>` | pitch 0, n 0 half closed, 1 closed: a small box over the body picture |
| `clip/shake/<frame>` | she shakes herself like a wet dog, whole body, from sitting to sitting |
| `clip/<mood>/<frame>` | `alert` `unsure` `worried` `droop`: her head only, from rest at frame 0 to the mood on the last frame, which is held |
| `watch/<x>/<y>` | her head only, following something with her eyes: x -3..3 towards the right of the screen, y -1..1 upwards. `watch/0/0` looks straight at you |
| `near/<part>/<frame>` | larger pack only. Close to the glass, whole picture, no live tail. Parts in order: `come` `sniff` `lick` `look` `back`; each starts where the one before ends, all of them joining in one pose at the glass (paws up, looking at you), `look` is a loop, `come` starts and `back` ends as `body/0/0` with the tail at rest. Joints hold a `near_t` instead of a pose: see `visit.h` |
| `hang/<part>/<frame>` | larger pack only, whole picture with her tail. `skid`: a loop, sitting braced with her claws slipping. `climb`: frame 0 is `peek/0`, the last is `body/0/0` with the tail at rest. `peek`: a loop, paws over the bottom edge of the screen and her face above it. `dangle`: a loop, hanging from her paws, which hold at (240, 48); drawn turned about that point |
| `hair`, `blocks` | flag PAK_RAW, formats in `hair.h` and `ragdoll.h` |
| `shadow` | PAK_RAW, 120x120 bytes of transparency covering the whole screen |
| `snd/<name>` | PAK_RAW, 16 kHz mono signed 16-bit |

Pictures are cropped to what is visible, with x, y, w and h multiples of 16 and inside the screen. The colour behind clear pixels is a blurred spread of the edge colours, so JPEG blocks do not darken the outline.

## Moods and turning
- The ears in `body/<yaw>/<pitch>` follow the yaw: at rest near 0, and from about 8 degrees outwards the ear on the high side goes up and the other folds out. Tipping the device therefore makes her unsure at no cost. Blinks of the same yaw match.
- `blocks` are stored with her ears where they rest (`EARS` on her card, `design/dogs/lebu.py`), so a pose of zeros is her resting pose for the app. Pictures of `body` and `lean` may carry joints too.

## Test data
`firmware/tests/data/blocks.bin` and `hair.bin` come from `design/model_bin.py` and use the pack formats. `firmware/tests/golden/*.png` are exact frames of the prototype made by `tools/proto.py`.
