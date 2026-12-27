#!/bin/zsh
# Build, install and talk to the app on a Mosaico. docs/run-it.md goes through it step by step.
#   tools/dev.sh sim [FRAMES]      build and run Espressif's desktop simulator, headless
#   tools/dev.sh build             build the firmware and its install bundle
#   tools/dev.sh install           build, then install on the Mosaico, with the core pack
#   tools/dev.sh code              the same without the artwork: much quicker when only code changed
#   tools/dev.sh push FILE.pak     send the full pack over the cable; the app takes it at the next start
#   tools/dev.sh shot FILE.png     device screenshot
#   tools/dev.sh rpc METHOD [TEXT] remote test command (see lebu_rpc.h)
#   tools/dev.sh log [LINES]       recent device log;  tools/dev.sh status   what is running
#   tools/dev.sh m ...             any other mosaico.py command
#
# Settings, all optional, from the environment:
#   MOSAICO_WORKSPACE   your copy of esp-mosaico-vibe                 (~/esp/esp-mosaico-vibe)
#   IDF_PATH            ESP-IDF at the commit that toolkit pins       (~/esp/esp-idf-mosaico)
#   LEBU_BUILD          where firmware is built. No spaces in it      (~/esp/lebu-build)
#   LEBU_PAK            the core pack that goes in with the app       (build/lebu-core.pak)
# Only one program at a time may talk to the device.
set -e -o pipefail
R=${0:A:h:h}
export IDF_CCACHE_ENABLE=1 IDF_PATH=${IDF_PATH:-$HOME/esp/esp-idf-mosaico} MOSAICO_WORKSPACE=${MOSAICO_WORKSPACE:-$HOME/esp/esp-mosaico-vibe}
# Some Pythons on a Mac have no certificates of their own, and every download fails.
[ -z "$SSL_CERT_FILE" ] && [ -f /etc/ssl/cert.pem ] && export SSL_CERT_FILE=/etc/ssl/cert.pem REQUESTS_CA_BUNDLE=/etc/ssl/cert.pem
W=$MOSAICO_WORKSPACE
# ESP-IDF cannot build in a path with a space in it, so firmware builds happen in a synced copy.
B=${LEBU_BUILD:-$HOME/esp/lebu-build}/firmware
PAK=${LEBU_PAK:-$R/build/lebu-core.pak}
export LEBU_PAK=${B:h}/lebu-core.pak
stop() { echo "dev: $1" >&2; exit 1 }
case $1 in sim|build|install|code|push|shot|rpc|log|status|m)
  [ -f $W/mosaico.py ] || stop "Espressif's toolkit is not at $W. Set MOSAICO_WORKSPACE: see docs/run-it.md"
  [ -d $IDF_PATH ] || stop "ESP-IDF is not at $IDF_PATH. Set IDF_PATH: see docs/run-it.md" ;;
esac
case $1 in build|install|code)
  [ -f "$PAK" ] || stop "there is no core pack at $PAK. Download lebu-core.pak from the releases page, or set LEBU_PAK" ;;
esac
# The board settings are generated once from its YAML; do it again when the YAML changes.
board_stamp() {
  local s=$(cat $B/shared/boards/esp-mosaico/bmgr/esp_mosaico/*.yaml | shasum | cut -c1-40)
  [ "$(cat $B/.board 2>/dev/null)" = "$s" ] && return
  [ -d $B/components/gen_bmgr_codes ] && rm -r "${B:?}/components/gen_bmgr_codes"
  echo $s > $B/.board
}
sync_copy() { mkdir -p $B; cmp -s "$PAK" $LEBU_PAK || cp "$PAK" $LEBU_PAK; rsync -a --delete --exclude=/build --exclude=/build-host --exclude=/managed_components --exclude=/dependencies.lock --exclude=/sdkconfig --exclude=/components/gen_bmgr_codes --exclude=/.gateway --exclude=/.board "$R/firmware/" $B/; board_stamp }
short() { tr -d '\r' | grep -vE '^$|Component paths|-- Components:' | cut -c1-260 }
# Only a plain build makes the generated board settings; an install stops without them.
board_made() { [ -d $B/components/gen_bmgr_codes ] || m game build --project $B 2>&1 | short; }
m() { python3 $W/mosaico.py --workspace $W "$@" }
c=$1; [ $# -gt 0 ] && shift
case $c in
  sim) [ "$(uname)" = Darwin ] && export PATH="$R/tools/hostcc:$PATH"; m game sim --project "$R/firmware" --headless --frames ${1:-120} ;;
  build) sync_copy; m game build --project $B 2>&1 | short ;;
  install) sync_copy; board_made; m iris system-update --project $B "$@" 2>&1 | short ;;
  code) sync_copy; board_made; unset LEBU_PAK; m iris system-update --project $B "$@" 2>&1 | short ;;   # the artwork partition is left alone
  push) "$R/tools/push_pack.sh" $B "$1" ;;
  shot) m iris screenshot --project $B "$1" ;;
  rpc) m iris rpc --project $B 7691 $1 --payload "${2:-}" ;;
  log) m iris logs --project $B --snapshot 2>&1 | short | tail -${1:-60} ;;
  status) m iris device-status --json --project $B | python3 -c "import json,sys;d=json.load(sys.stdin)['device'];print({k:d[k] for k in('boot_id_text','firmware_mode','project_name','free_internal','min_free_internal','free_spiram','crash_count','reset_reason','uptime_us')})" ;;
  m) m "$@" ;;
  *) sed -n 2,20p $0; exit 1 ;;
esac
