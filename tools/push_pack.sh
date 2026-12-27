#!/usr/bin/env bash
# Send the full pack to the Mosaico's large storage, and check that it arrived whole. Used by tools/dev.sh push.
# usage: push_pack.sh FIRMWARE_BUILD_DIR FILE.pak
# It goes up as next.pak, because a file the app has open cannot be replaced. At its next start the app checks it and swaps it in.
# mosaico.py has no command for files, so this holds its gateway open and uses that directly. The app must be running.
set -euo pipefail
project=$1; file=$2; W=${MOSAICO_WORKSPACE:-$HOME/esp/esp-mosaico-vibe}
[ -f "$file" ] || { echo "push: there is no $file" >&2; exit 1; }
[ "$(head -c 4 "$file")" = LEBU ] || { echo "push: $file is not an artwork pack" >&2; exit 1; }
m() { python3 "$W/mosaico.py" --workspace "$W" "$@"; }
sum() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64; }
device=$(m iris device-status --json --project "$project" 2>/dev/null | python3 -c "import json,sys; print(json.load(sys.stdin).get('device_id') or '')" 2>/dev/null || true)
[ -n "$device" ] || { echo "push: the device does not answer. If its screen is alive, unplug the cable and plug it back in" >&2; exit 1; }
log=$(mktemp)
python3 "$W/mosaico.py" --workspace "$W" iris run --project "$project" >"$log" 2>&1 & gateway=$!
trap 'kill -TERM $gateway 2>/dev/null; wait $gateway 2>/dev/null; rm -f "$log"' EXIT     # TERM: a script's background jobs ignore INT
url=
for _ in $(seq 40); do
  url=$(grep -oE "http://127.0.0.1:[0-9]+" "$log" | tail -1 || true)
  [ -n "$url" ] && break
  kill -0 $gateway 2>/dev/null || break
  sleep 1
done
[ -n "$url" ] || { echo "push: no gateway" >&2; cat "$log" >&2; exit 1; }
want=$(sum "$file")
send() {
  curl -sS -m 3000 -X PUT -H "Expect:" -H "Content-Type: application/octet-stream" --data-binary @"$file" \
    "$url/v2/devices/$device/file?volume=nand&path=next.pak&overwrite=true" |
    python3 -c "import json,sys; d=json.load(sys.stdin); f=d.get('file') or {}; print(f.get('sha256') or 'failed: '+json.dumps(d.get('error') or d)[:300])"
}
for _ in $(seq 10); do got=$(send); case $got in *"data link"*) sleep 2 ;; *) break ;; esac; done     # the data link comes up a few seconds after the gateway
[ "$got" = "$want" ] || { echo "push: it did not arrive whole: $got" >&2; exit 1; }
echo "ok: $(wc -c <"$file" | tr -d ' ') bytes, fingerprint matches. Restart the app: tools/dev.sh m iris restart --project $project"
