#!/bin/bash
# Screenshot tour (gamedata/scripts/zz_shot_tour.script of the fixture): loads the autotest save, visits
# the tour's places on several levels, four views each, then quits. Headless (tools/headless.sh).
#   tools/shot_tour.sh <out-dir> [timeout_s=2400] [extra engine args...]
# Env: XR_FIXTURE (default build/fixture-gamma), XR_REAL_BIN (default build/monolith/xray_vk), TOUR_START (first target, 1),
#      LTX (default user_shots.ltx). The GAMMA install is mounted read-only.
# Output: the screenshots and the engine log in <out-dir>.
set -u
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
OUT=$(mkdir -p "$1" && cd "$1" && pwd) || exit 1
TIMEOUT=${2:-2400}
shift $(( $# >= 2 ? 2 : 1 ))
FIX=${XR_FIXTURE:-$ROOT/build/fixture-gamma}
APP=$FIX/appdata
LOG=$APP/logs/xray_$(id -un).log
[ -f "$FIX/gamedata/scripts/zz_shot_tour.script" ] || { echo "no zz_shot_tour.script in $FIX"; exit 1; }
mkdir -p "$APP/screenshots"
before=$(ls "$APP/screenshots" | wc -l)
echo "${TOUR_START:-1}" > "$APP/shot_tour.txt"
rm -f "$LOG"
cd "$FIX" || exit 1
XR_NO_MSGBOX=1 timeout "$TIMEOUT" bwrap --die-with-parent --dev-bind / / --ro-bind "$HOME/Games/gamma" "$HOME/Games/gamma" \
    "$ROOT/tools/headless.sh" -nointro -dbg -ltx "${LTX:-user_shots.ltx}" "$@" \
    -start "server(autotest/single/alife/load) client(localhost)" < /dev/null > "$OUT/tour.out" 2>&1
rc=$?
rm -f "$APP/shot_tour.txt"
# the newest screenshots are this tour's
ls -t "$APP/screenshots" | head -n $(( $(ls "$APP/screenshots" | wc -l) - before )) | while read -r f; do
    mv "$APP/screenshots/$f" "$OUT/"
done
cp "$LOG" "$OUT/engine.log" 2>/dev/null
echo "exit $rc; $(ls "$OUT" | grep -ciE '\.(png|jpg)$') screenshots; tour lines:"
grep "\[shot_tour\]" "$OUT/engine.log" 2>/dev/null | tail -n 40
