#!/bin/bash
# Compiles every mod's own R4 shaders (gamedata/shaders/r3/*.vs|ps|gs|hs|ds|cs) the way the engine does
# (vk_shaders: D3DCompile -> HLSL rewrite -> DXC -> SPIR-V, reflection), each mod on top of a base shader
# tree: vanilla Anomaly and GAMMA. A shader counts as failing only if it fails on both bases (a mod made
# for one base may include headers the other changed). The mods are only read.
#   tools/mod_shader_scan.sh [mods-dir] [out-dir]
# Defaults: ~/Games/gamma/gamma/mods, build/mod_shader_scan. Env: VK_SHADERS (default
# build/monolith-mt/vk_shaders). Output: <out>/failures.txt ("mod | file | error"), <out>/summary.txt.
set -u
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
MODS=${1:-$HOME/Games/gamma/gamma/mods}
OUT=${2:-$ROOT/build/mod_shader_scan}
VKS=${VK_SHADERS:-$ROOT/build/monolith-mt/vk_shaders}
BASES=("$ROOT/build/shaders/anomaly" "$ROOT/build/shaders/gamma")
[ -x "$VKS" ] || { echo "no $VKS"; exit 1; }
mkdir -p "$OUT"
: > "$OUT/failures.txt"
WORK=$(mktemp -d "$OUT/work.XXXX")
trap 'rm -rf "$WORK"' EXIT
mods_with=0 files=0 failed=0
for mod in "$MODS"/*/; do
    mod=${mod%/}
    r3=$(find -L "$mod" -maxdepth 4 -type d -ipath '*/gamedata/shaders/r3' | head -1)
    [ -n "$r3" ] || continue
    mapfile -t own < <(find -L "$r3" -maxdepth 1 -type f -iregex '.*\.\(vs\|ps\|gs\|hs\|ds\|cs\)' -printf '%f\n' | tr 'A-Z' 'a-z' | sort -u)
    [ ${#own[@]} -gt 0 ] || continue
    mods_with=$((mods_with + 1))
    files=$((files + ${#own[@]}))
    printf '%s\n' "${own[@]}" > "$WORK/list"
    declare -A fail_on=()
    declare -A err=()
    for bi in "${!BASES[@]}"; do
        base=${BASES[$bi]}
        tree=$WORK/t$bi
        rm -rf "$tree"
        mkdir -p "$tree/r3"
        for d in "$base"/*; do [ "$(basename "$d")" = r3 ] || ln -s "$d" "$tree/"; done
        for f in "$base"/r3/*; do ln -s "$f" "$tree/r3/$(basename "$f")"; done
        # the mod's whole r3 folder (headers too), names lower-cased like the engine's file system
        find -L "$r3" -maxdepth 1 -type f -print0 | while IFS= read -r -d '' f; do
            ln -sfn "$f" "$tree/r3/$(basename "$f" | tr 'A-Z' 'a-z')"
        done
        while IFS= read -r line; do
            f=${line#  failed: }
            name=${f%%: *}
            fail_on[$name]=$(( ${fail_on[$name]:-0} + 1 ))
            err[$name]=${f#*: }
        done < <(timeout 600 "$VKS" "$tree" "$WORK/spv" "$WORK/list" 2>/dev/null | grep '^  failed: ')
    done
    for name in "${!fail_on[@]}"; do
        if [ "${fail_on[$name]}" -ge ${#BASES[@]} ]; then
            echo "$(basename "$mod") | $name | ${err[$name]}" >> "$OUT/failures.txt"
            failed=$((failed + 1))
        fi
    done
    unset fail_on err
done
{
    echo "mods with shaders: $mods_with, shader files: $files, failing on every base: $failed"
    echo "by error:"
    cut -d'|' -f3 "$OUT/failures.txt" | sed -E 's/^ *//; s/[0-9]+:[0-9]+//g' | sort | uniq -c | sort -rn | head -30
} | tee "$OUT/summary.txt"
