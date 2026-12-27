#!/usr/bin/env bash
# Pours her blocks on your computer, and writes down which block makes which sound.
#   tools/score.sh OUT_DIR        see tools/score.c for what it writes
# tools/readme/score.py makes the picture and the film from it.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); C=$R/firmware/components/lebu_core
[ $# -eq 1 ] || { sed -n '2,4s/^# //p' "$0" >&2; exit 2; }
mkdir -p "$1"
others=(); for f in "$C"/src/*.c; do case $(basename "$f") in mixer.c) ;; *) others+=("$f") ;; esac; done     # score.c has mixer.c in it
"${CC:-cc}" -O2 -std=gnu11 -w "-I$C/include" "-I$R/tools" "$R/tools/score.c" "${others[@]}" -lm -o "$1/score"
"$1/score" "$R/firmware/sounds" "$1"
