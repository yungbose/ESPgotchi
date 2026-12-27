#!/usr/bin/env bash
# Takes the app's frames apart into their layers, on your computer.
#   tools/take_apart.sh PACK OUT_DIR FROM TO < SCRIPT      seconds; see tools/take_apart.c for what it writes
# tools/readme/layers.py makes the picture in the README from it.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); C=$R/firmware/components/lebu_core; CC=${CC:-cc}
[ $# -eq 4 ] || { sed -n '2,4s/^# //p' "$0" >&2; exit 2; }
mkdir -p "$2"
others=(); for f in "$C"/src/*.c; do [ "$(basename "$f")" = lebu.c ] || others+=("$f"); done      # take_apart.c has lebu.c in it
"$CC" -O2 -std=gnu11 -w -I"$C/include" -I"$C/src" -I"$R/tools" "$R/tools/take_apart.c" "${others[@]}" -lm -o "$2/take_apart"
"$2/take_apart" "$1" "$2" 7 "$3" "$4" > /dev/null
