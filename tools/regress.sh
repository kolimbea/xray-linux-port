#!/bin/bash
# Regression check of an engine build against a stored reference: speed (two run_level.sh runs) and
# picture (zz_level_shots: 8 views per level, compared by tools/imgdiff.py). Every engine change that
# claims "faster" or "same picture" goes through this (main rule: optimization and compatibility).
#   tools/regress.sh [--update] [--no-perf] [--no-shots]
#     --update   store this build's results as the new reference instead of comparing
# Env: XR_BIN (absolute; default build/monolith-mt/xray_vk), XR_FIXTURE (default build/fixture-gamma),
#      LEVELS (default "l05_bar l01_escape"), WINDOWS (stats windows per perf run, default 8),
#      SHOTS_LTX (settings of the screenshot runs, default user_shots.ltx), XR_REGRESS_DIR (default build/regress), limits: LIM_GPU / LIM_FRAME / LIM_P99 (percent, 4 / 6 / 15),
#      RUNS (perf runs per binary, default 2), PERF_AB (default 1: when the reference stored its binary, run it
#      alternately with the new one in this session and compare those runs; 0 = compare with the stored numbers).
# The laptop GPU switches between two speeds (~15.5 / ~17.7 ms on the Bar) independent of the build, so stored
# numbers from another session are not comparable: the in-session alternating A/B is the default.
# Runs on a private Xwayland (:7), so it works with the screens off. GAMMA is mounted read-only.
# Exit 0 = no regression, 1 = regression or a failed run.
set -u
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
BIN=${XR_BIN:-$ROOT/build/monolith-mt/xray_vk}
FIX=${XR_FIXTURE:-$ROOT/build/fixture-gamma}
APP=$FIX/appdata
DIR=${XR_REGRESS_DIR:-$ROOT/build/regress}
LEVELS=${LEVELS:-l05_bar l01_escape}
WINDOWS=${WINDOWS:-8}
RUNS=${RUNS:-2}; PERF_AB=${PERF_AB:-1}
LIM_GPU=${LIM_GPU:-4}; LIM_FRAME=${LIM_FRAME:-6}; LIM_P99=${LIM_P99:-15}
LOG=$APP/logs/xray_$(id -un).log
update=0; perf=1; shots=1
for a in "$@"; do case $a in
    --update) update=1 ;; --no-perf) perf=0 ;; --no-shots) shots=0 ;;
    *) echo "unknown option $a"; exit 2 ;;
esac; done
case $BIN in /*) ;; *) echo "XR_BIN must be absolute"; exit 2 ;; esac
[ -x "$BIN" ] || { echo "no binary $BIN"; exit 2; }
[ -f "$FIX/gamedata/scripts/zz_level_shots.script" ] || { echo "no zz_level_shots.script in $FIX"; exit 2; }
if pgrep -x xray_vk >/dev/null || pgrep -x "X-RAY Primary t" >/dev/null; then echo "a game is already running"; exit 2; fi

NEW=$DIR/new; REF=$DIR/ref
rm -rf "$NEW"; mkdir -p "$NEW/shots"

Xwayland :7 -geometry 1920x1080 >/dev/null 2>&1 &
XP=$!
trap 'kill $XP 2>/dev/null; rm -f "$APP/level_shots.txt"' EXIT
sleep 3
export DISPLAY=:7 SDL_VIDEO_DRIVER=x11
fail=0

if [ $shots = 1 ]; then
    mkdir -p "$APP/screenshots"
    for lv in $LEVELS; do
        before=$(ls "$APP/screenshots" | wc -l)
        echo "$lv" > "$APP/level_shots.txt"
        rm -f "$LOG"
        ( cd "$FIX" && XR_NO_MSGBOX=1 timeout 600 bwrap --die-with-parent --dev-bind / / \
            --ro-bind "$HOME/Games/gamma" "$HOME/Games/gamma" "$BIN" -nointro -ltx "${SHOTS_LTX:-user_shots.ltx}" \
            -start "server(autotest/single/alife/load) client(localhost)" < /dev/null > "$NEW/$lv.out" 2>&1 )
        rc=$?
        rm -f "$APP/level_shots.txt"
        cp "$LOG" "$NEW/$lv.log" 2>/dev/null
        n=$(( $(ls "$APP/screenshots" | wc -l) - before ))
        i=0
        ls -tr "$APP/screenshots" | tail -n "$n" | while read -r f; do
            mv "$APP/screenshots/$f" "$NEW/shots/${lv}_$i.${f##*.}"; i=$((i + 1))
        done
        fatal=$(grep -caE "FATAL|stack trace" "$NEW/$lv.log" 2>/dev/null)
        echo "shots $lv: exit $rc, $n screenshots, ${fatal:-0} fatal lines"
        { [ "$n" -ne 8 ] || [ "${fatal:-0}" -ne 0 ]; } && fail=1
    done
fi

# median of column $2 of "vk stats" in-level lines (first 2 windows skipped)
stat_median() { grep -aE "vk stats.* [0-9]{4,} draws" "$1" | tail -n +3 | sed -E "$2" | sort -n |
    awk '{a[NR]=$1} END{if (NR) printf "%.2f", a[int((NR+1)/2)]; else printf "0"}'; }
# perf_run <binary> <libxrCore dir> <tag>: one run_level.sh run, appends "frame F gpu G p99 P" to $NEW/perf_<tag>.txt
perf_run() {
    local k=$(( $(cat "$NEW/perf_$3.txt" 2>/dev/null | wc -l) + 1 ))
    DISPLAY=:7 XR_BIN=$1 LD_LIBRARY_PATH=$2 HANG_S=150 "$ROOT/tools/run_level.sh" "$WINDOWS" 500 > "$NEW/perf_$3$k.out" 2>&1
    cp "$LOG" "$NEW/perf_$3$k.log" 2>/dev/null
    local f g p
    f=$(stat_median "$NEW/perf_$3$k.log" 's/.*stats: ([0-9.]+) ms\/frame.*/\1/')
    g=$(stat_median "$NEW/perf_$3$k.log" 's/.*GPU ([0-9.]+) ms.*/\1/')
    p=$(stat_median "$NEW/perf_$3$k.log" 's/.*p99 ([0-9.]+) ms.*/\1/')
    echo "frame $f gpu $g p99 $p" >> "$NEW/perf_$3.txt"
    echo "perf $3 run $k: frame $f ms, GPU $g ms, p99 $p ms"
    [ "$g" = 0 ] && fail=1
}
NEW_LIB=$(dirname "$BIN")/src/xrCore
ab=0
[ $update = 0 ] && [ "$PERF_AB" = 1 ] && [ -x "$REF/bin/xray_vk" ] && ab=1
if [ $perf = 1 ]; then
    for r in $(seq "$RUNS"); do
        # ref first in odd rounds, new first in even ones: neither side always gets the warm/cold slot
        if [ $ab = 1 ] && [ $((r % 2)) = 1 ]; then perf_run "$REF/bin/xray_vk" "$REF/bin" ref; fi
        perf_run "$BIN" "$NEW_LIB" new
        if [ $ab = 1 ] && [ $((r % 2)) = 0 ]; then perf_run "$REF/bin/xray_vk" "$REF/bin" ref; fi
    done
    cp "$NEW/perf_new.txt" "$NEW/perf.txt" 2>/dev/null
fi

if [ $update = 1 ]; then
    [ $fail = 1 ] && { echo "runs failed: reference NOT updated"; exit 1; }
    mkdir -p "$REF"
    [ $shots = 1 ] && { rm -rf "$REF/shots"; cp -r "$NEW/shots" "$REF/"; }
    [ $perf = 1 ] && cp "$NEW/perf.txt" "$REF/perf.txt"
    # keep the binary (and its libxrCore.so: the RUNPATH points at the build dir) for in-session A/B later
    mkdir -p "$REF/bin" && cp "$BIN" "$REF/bin/xray_vk" && cp "$NEW_LIB/libxrCore.so" "$REF/bin/" ||
        echo "warning: reference binary not stored, later checks compare with stored numbers"
    git -C "$ROOT/build/mt-wt" log --oneline -1 > "$REF/engine.txt" 2>/dev/null
    echo "reference updated ($(cat "$REF/engine.txt" 2>/dev/null))"; exit 0
fi

[ -d "$REF" ] || { echo "no reference in $REF: run with --update on a known-good build first"; exit 1; }
echo "reference: $(cat "$REF/engine.txt" 2>/dev/null)"
if [ $shots = 1 ]; then
    python3 "$ROOT/tools/imgdiff.py" "$REF/shots" "$NEW/shots" --diff-dir "$NEW/diff" || fail=1
fi
if [ $perf = 1 ] && [ -f "$REF/perf.txt" ]; then
    REFP=$REF/perf.txt; [ $ab = 1 ] && REFP=$NEW/perf_ref.txt
    echo "perf compared with: $([ $ab = 1 ] && echo "reference binary run in this session" || echo "stored reference numbers")"
    # the best (lowest) run on each side: a slow run from background load or the slow GPU state is not a regression
    best() { awk -v k="$2" '{for (i = 1; i < NF; i++) if ($i == k) v = $(i + 1); if (m == "" || v < m) m = v} END{print m}' "$1"; }
    for k in gpu frame p99; do
        lim=$LIM_GPU; [ $k = frame ] && lim=$LIM_FRAME; [ $k = p99 ] && lim=$LIM_P99
        o=$(best "$REFP" $k); n=$(best "$NEW/perf.txt" $k)
        verdict=$(awk -v o="$o" -v n="$n" -v l="$lim" 'BEGIN{d = (n - o) / o * 100; printf "%+.1f %% %s", d, (d > l ? "OVER" : "ok")}')
        echo "perf $k: $o -> $n ms ($verdict, limit +$lim %)"
        case $verdict in *OVER) fail=1 ;; esac
    done
fi
[ $perf = 1 ] && echo "note: best-of runs only rule out a slowdown; a gain is a claim only with XR_VK_AB or many runs"
[ $fail = 0 ] && echo "REGRESS: OK" || echo "REGRESS: FAILED (details in $NEW)"
exit $fail
