#!/bin/bash
# Compiles a game's whole R4 shader tree with every settings variant of tools/shader_variants.txt
# (tests/vk_shaders with VK_SHADERS_VARIANTS): finds shader errors that only show with some options
# (MSAA, sun/SSAO quality, SSFX quality, skinning...) before a player meets them at load.
#   tools/shader_variants.sh <game-dir> [out-dir] [variants-file]
# <game-dir>: a folder with gamedata/shaders (the launcher's game folder, a fixture); its shaders go over
# the base tree (env BASE, default build/shaders/anomaly: Anomaly's exported shaders), the way the game's
# file system stacks them. Only reads the game. Output: <out>/report.txt (failures by variant), <out>/vk_shaders.log.
set -u
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
GAME=${1:?game folder with gamedata/shaders}
OUT=${2:-$ROOT/build/shader_variants}
VARIANTS=${3:-$ROOT/tools/shader_variants.txt}
BASE=${BASE:-$ROOT/build/shaders/anomaly}
VKS=${VK_SHADERS:-$ROOT/build/monolith-mt/vk_shaders}
[ -x "$VKS" ] || { echo "no $VKS (ninja -C build/monolith-mt vk_shaders)"; exit 1; }
SH=$(find -L "$GAME/gamedata" -maxdepth 1 -iname shaders -type d | head -1)
[ -n "$SH" ] || { echo "no gamedata/shaders in $GAME"; exit 1; }
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
TREE=$(mktemp -d "$OUT/tree.XXXX")
trap 'rm -rf "$TREE"' EXIT
# base first, then the game's files over it; paths lower-cased like the engine's file system
for src in "$BASE" "$SH"; do
    src=$(cd "$src" && pwd -P)
    find -L "$src" -type f -print0 | while IFS= read -r -d '' f; do
        rel=$(printf '%s' "${f#"$src"/}" | tr 'A-Z' 'a-z')
        mkdir -p "$TREE/$(dirname "$rel")"
        ln -sfn "$f" "$TREE/$rel"
    done
done
VK_SHADERS_VARIANTS=$VARIANTS timeout 3600 "$VKS" "$TREE" "$OUT/spv" > "$OUT/vk_shaders.log" 2>&1
rm -rf "$OUT/spv"
{
    echo "game: $GAME"
    grep -E '^(variants:|files )' "$OUT/vk_shaders.log"
    # failures of the default set, then those that only a variant shows
    grep '^  failed: ' "$OUT/vk_shaders.log" | sed 's/^  failed: //' > "$OUT/failed.txt"
    grep -v '^[^:]*\]: ' "$OUT/failed.txt" | sed 's/^/default: /'
    base=$(grep -v '^[^:]*\]: ' "$OUT/failed.txt" | cut -d: -f1)
    grep '^[^:]*\]: ' "$OUT/failed.txt" | while IFS= read -r l; do
        f=${l%%[*}
        printf '%s\n' "$base" | grep -qxF "$f" || echo "variant only: $l"
    done | sort > "$OUT/variant_only.txt"
    cat "$OUT/variant_only.txt"
    echo "variant-only failures by variant:"
    sed -E 's/^variant only: [^[]*\[([^]]*)\].*/\1/' "$OUT/variant_only.txt" | sort | uniq -c | sort -rn
} > "$OUT/report.txt"
cat "$OUT/report.txt" | head -60
