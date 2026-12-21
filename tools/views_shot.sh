#!/bin/bash
# Matched-view screenshots (tools/fixtures/zz_views_shot.script) into build/tmp/views_<tag>/<n>_<view>_<dir>.png.
# Usage: tools/views_shot.sh <tag> <fixture dir> [mods|realistic]   (env: XR_BIN absolute, VIEWS_AROUND=1 adds 4 sky directions at noon/dusk, VIEWS_DEBUG=1 adds the
# realistic debug views, other XR_* passed through)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TAG=$1 FX=$(cd "$2" && pwd) SET=${3:-mods}
F=$FX/appdata U=$F/user_bench.ltx OUT=$ROOT/build/tmp/views_$TAG
mkdir -p "$OUT"
while pgrep -x "X-RAY Primary t" >/dev/null; do sleep 2; done
cp "$U" "$OUT/user_bench.ltx.bak"
python3 - "$U" "$SET" <<'P'
import sys; p,m=sys.argv[1:]; L=[l for l in open(p,encoding='latin-1').read().split('\n') if not l.startswith('r__shader_set ')]
L.insert(1,'r__shader_set '+m); open(p,'w',encoding='latin-1').write('\n'.join(L))
P
echo "${VIEWS_DEBUG:+debug} ${VIEWS_AROUND:+around}" > "$F/views_shot.txt"; before=$(ls "$F/screenshots" | wc -l); cb=$(ls "$F/logs" | grep -c crash_)
XR_FIXTURE=$FX "$ROOT/tools/run_level.sh" 99 300 > "$OUT/run.txt" 2>&1
unlink "$F/views_shot.txt"; cp "$OUT/user_bench.ltx.bak" "$U"
LOG=$F/logs/xray_$(id -un).log; cp "$LOG" "$OUT/xray.log"
n=$(( $(ls "$F/screenshots" | wc -l) - before ))
# screenshots in time order map to the "[views_shot] <n> <view> <dir>" lines
mapfile -t names < <(grep -oE '\[views_shot\] [0-9]+ [a-z_0-9]+ [a-z]+' "$LOG" | awk '{printf "%02d_%s_%s\n",$2,$3,$4}')
i=0; for f in $(ls -tr "$F/screenshots" | tail -n $n); do mv "$F/screenshots/$f" "$OUT/${names[$i]:-extra_$i}.png"; i=$((i+1)); done
echo "views_$TAG: $n shots, new crash logs $(( $(ls "$F/logs" | grep -c crash_) - cb ))"
grep -E 'views_shot\] (at|done)|FATAL|! vk.*(fail|error)' "$OUT/xray.log" | head -5
