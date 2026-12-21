#!/bin/bash
# Static-camera flicker test: 12 consecutive frames (XR_VK_SCREENSHOT series) of run_level 99 per variant;
# prints the mean frame-to-frame MAE at full size and at 25 % (film grain averaged out), x255.
# Variants: edit the run lines (name, r__shader_set, XR_SHADER_SET_DIR). Restores user_bench.ltx.
cd "$(dirname "$0")/.."
F=build/fixture-gamma/appdata; O=build/tmp/flick; mkdir -p $O
cp $F/user_bench.ltx build/tmp/setab_orig.ltx
run() { # name set devdir
  cp build/tmp/setab_orig.ltx $F/user_bench.ltx; printf "r__shader_set $2\n" >> $F/user_bench.ltx
  mkdir -p $O/$1; for f in $O/$1/*.png; do [ -e "$f" ] && unlink "$f"; done
  XR_SHADER_SET_DIR=$3 XR_VK_SCREENSHOT=$PWD/$O/$1/f%d.png XR_VK_SCREENSHOT_EVERY=1 XR_VK_SCREENSHOT_FROM=4000 XR_VK_SCREENSHOT_COUNT=12 XR_BIN=$PWD/build/monolith-mt/xray_vk tools/run_level.sh 99 150 > $O/$1.run 2>&1
  n=$(ls $O/$1 | wc -l); s=0; c=0
  for i in $(seq 1 11); do a=$O/$1/f$((i-1)).png; b=$O/$1/f$i.png; [ -e $a ] && [ -e $b ] || continue
    d=$(magick compare -metric MAE $a $b null: 2>&1 | sed 's/.*(\(.*\)).*/\1/'); s=$(echo "$s + $d" | bc -l); c=$((c+1)); done
  s2=0; for i in $(seq 1 11); do d=$(magick compare -metric MAE \( $O/$1/f$((i-1)).png -resize 25% \) \( $O/$1/f$i.png -resize 25% \) null: 2>&1 | sed "s/.*(\(.*\)).*/\1/"); s2=$(echo "$s2 + $d" | bc -l); done
  echo "$1 lowfreq $(echo "$s2 / 11 * 255" | bc -l | cut -c1-6) frames $n pairs $c meanMAE $(echo "if ($c>0) $s / $c * 255 else 0" | bc -l | cut -c1-6)"
}
run mods mods ""
run realistic realistic ""
cp build/tmp/setab_orig.ltx $F/user_bench.ltx
