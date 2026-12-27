#!/usr/bin/env bash
# Finds out which block makes which sound while they pour, on your computer.
#   tools/score.sh PACK OUT_DIR < SCRIPT        what tools/preview.sh writes, and score.txt and flash.gray: see tools/score.c
# tools/readme/score.py makes the picture in the README from it.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); C=$R/firmware/components/lebu_core; CC=${CC:-cc}
[ $# -eq 2 ] || { sed -n '2,4s/^# //p' "$0" >&2; exit 2; }
mkdir -p "$2"; cat > "$2/script.txt"; "$R/tools/preview.sh" "$1" "$2" < "$2/script.txt" > /dev/null
flags=(-O2 -std=gnu11 -w "-I$C/include" "-I$C/src" "-I$R/tools")
"$CC" -DHEARD "${flags[@]}" "$R/tools/score.c" -lm -o "$2/heard"
"$2/heard" "$R/firmware/sounds" "$2/sounds.txt" "$2/again.wav" "$2/score.txt"
cmp "$2/again.wav" "$2/sound.wav"               # writing it down changed nothing
others=(); for f in "$C"/src/*.c; do [ "$(basename "$f")" = lebu.c ] || others+=("$f"); done      # score.c has lebu.c in it
"$CC" "${flags[@]}" "$R/tools/score.c" "${others[@]}" -lm -o "$2/blocks"
pack=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); out=$(cd "$2" && pwd); cd "$R"       # scripts name recordings from the top of the repository
"$out/blocks" "$pack" "$out" 7 < "$out/script.txt" > /dev/null
