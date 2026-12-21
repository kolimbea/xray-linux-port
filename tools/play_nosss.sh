#!/bin/bash
# Play test without SSS: GAMMA with "Screen Space Shaders" unticked (build/fixture-nosss, tools/make_fixture_gamma.py
# --disable), our replacements on and max settings in its user.ltx. Loads the autotest save; while
# appdata/spawn_garbage.txt exists the zz_spawn_garbage fixture moves to Garbage, noon, clear, saves garbage_day.
# Usage: tools/play_nosss.sh [binary]   (default build/night-1220/xray_vk_nosss3); PLAY_WEATHER (default w_clear1)
set -u
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
BIN=$(readlink -f "${1:-$ROOT/build/night-1220/xray_vk_nosss3}")
FIX="$ROOT/build/fixture-nosss"
GAMMA="$HOME/Games/gamma"
[ -x "$BIN" ] || { echo "no binary $BIN" >&2; exit 1; }
pgrep -f "^$BIN" >/dev/null && { echo "the game is already running" >&2; exit 1; }
cd "$FIX" || exit 1
SAVE=autotest; [ -e appdata/savedgames/garbage_day.scop ] && grep -q done appdata/spawn_garbage.txt 2>/dev/null && SAVE=garbage_day
export PLAY_WEATHER=${PLAY_WEATHER-w_clear1}
exec bwrap --die-with-parent --dev-bind / / --ro-bind "$GAMMA" "$GAMMA" "$BIN" -nointro \
	-start "server($SAVE/single/alife/load) client(localhost)" > "$FIX/appdata/logs/launcher.out" 2>&1
