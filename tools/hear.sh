#!/usr/bin/env bash
# The app's own mixer, played over a list of events: tools/hear.sh SOUNDS_DIR EVENTS.txt OUT.wav
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); core=$R/firmware/components/lebu_core
bin=$(mktemp "${TMPDIR:-/tmp}/lebu-hear.XXXXXXXX")
trap 'rm -f "$bin"' EXIT
"${CC:-cc}" -O2 -std=gnu11 -w -I"$core/include" "$R/tools/hear.c" "$core/src/mixer.c" -lm -o "$bin"
"$bin" "$@"
