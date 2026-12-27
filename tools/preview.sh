#!/usr/bin/env bash
# Runs the app's own C code on your computer and films it.
#   tools/preview.sh [PACK]                        the starter artwork, or yours, shaken by a real hand: build/preview/heard.mp4
#   tools/preview.sh PACK OUT_DIR [SEED] < SCRIPT  your pack, your folder, your script: see tools/preview.c and tools/films/
# OUT_DIR gets preview.mp4 (silent), heard.mp4 (with sound), a PNG for every "shot", and hand.txt (how the device moved).
# Needs a C compiler and ffmpeg. Only "shot" needs Python, with numpy and Pillow.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); CC=${CC:-cc}
pack=${1:-$R/art/starter.pak}; out=${2:-$R/build/preview}; seed=${3:-7}
need() { command -v "$1" >/dev/null || { echo "preview: $1 is missing. $2" >&2; exit 1; }; }
need "$CC" "On a Mac: xcode-select --install. On Debian or Ubuntu: sudo apt install build-essential"
need ffmpeg "On a Mac: brew install ffmpeg. On Debian or Ubuntu: sudo apt install ffmpeg"
[ -f "$pack" ] || { echo "preview: there is no pack at $pack" >&2; exit 1; }
if [ $# -lt 2 ]; then exec < "$R/tools/films/first.txt"; fi
mkdir -p "$out"
"$CC" -O2 -std=gnu11 -w -I"$R/firmware/components/lebu_core/include" -I"$R/tools" "$R/tools/preview.c" "$R"/firmware/components/lebu_core/src/*.c -lm -o "$out/preview"
# Scripts name recordings from the top of the repository.
pack=$(cd "$(dirname "$pack")" && pwd)/$(basename "$pack"); out=$(cd "$out" && pwd); cd "$R"
"$out/preview" "$pack" "$out" "$seed" | ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgb565le -s 480x480 -r 60 -i - -pix_fmt yuv420p -crf 16 "$out/preview.mp4"
"$R/tools/hear.sh" "$R/firmware/sounds" "$out/sounds.txt" "$out/sound.wav"
ffmpeg -y -loglevel error -i "$out/preview.mp4" -i "$out/sound.wav" -c:v copy -c:a aac -b:a 160k "$out/heard.mp4"
for f in "$out"/*.565; do [ -e "$f" ] || continue; python3 "$R/tools/view565.py" "$f" "${f%.565}.png"; rm "$f"; done
echo "$out/heard.mp4"
