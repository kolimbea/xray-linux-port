#!/bin/bash
# usage: shadow_run.sh <label> <shadow_test.txt content, e.g. "barman\n"> [sed expr for user.ltx]. Env passes to the game
# (XR_VK_VALIDATION=1 ...), T = timeout s (240). Fixture build/fixture-sss24rel; user.ltx is restored; keypress_on_start is
# turned off for the run (on: the game waits on the load screen, game time stands still and the fixture never runs).
# Log -> $OUT/<label>.log, shots -> $OUT/shots_<label>; tools/flicker.py $OUT/shots_a $OUT/shots_b compares still frames.
F=/home/verboten/projects/xray-linux-port/build/fixture-sss24rel; S=$(realpath -m "${OUT:-/home/verboten/projects/xray-linux-port/build/shadow-runs}"); mkdir -p $S; L=$1
for i in $(seq 60); do pgrep -f "monolith-mt/xray_vk -nointro" >/dev/null || break; sleep 1; done
: > $F/appdata/logs/xray_verboten.log
cp $F/appdata/user.ltx $S/user.ltx.bak
cp /home/verboten/projects/xray-linux-port/tools/fixtures/zz_shadow_flicker_test.script $F/gamedata/scripts/
printf "%b" "$2" > $F/appdata/shadow_test.txt
sed -i "s/^keypress_on_start on/keypress_on_start off/" $F/appdata/user.ltx
[ -n "$3" ] && sed -i "$3" $F/appdata/user.ltx
mkdir -p $S/shots_$L
cd $F; XR_NO_MSGBOX=1 timeout ${T:-240} nice bwrap --die-with-parent --dev-bind / / --ro-bind "$HOME/Games/gamma" "$HOME/Games/gamma" \
  /home/verboten/projects/xray-linux-port/build/monolith-mt/xray_vk -nointro -start "server(autotest/single/alife/load) client(localhost)"
rc=$?; echo rc $rc
cp $F/appdata/logs/xray_verboten.log $S/${L}_try1.log
if [ $rc = 1 ]; then sleep 15; XR_NO_MSGBOX=1 timeout ${T:-240} nice bwrap --die-with-parent --dev-bind / / --ro-bind "$HOME/Games/gamma" "$HOME/Games/gamma" /home/verboten/projects/xray-linux-port/build/monolith-mt/xray_vk -nointro -start "server(autotest/single/alife/load) client(localhost)"; echo retry rc $?; fi
sleep 5
cp $S/user.ltx.bak $F/appdata/user.ltx
mv $F/appdata/screenshots/* $S/shots_$L/ 2>/dev/null
cp $F/appdata/logs/xray_verboten.log $S/$L.log
rm -f $F/appdata/shadow_test.txt
echo vuid $(grep -ci "vuid" $S/$L.log)
grep "TEMP_SDIAG mix\|shadow_test\] \(at\|done\|no \)\|FATAL\|stack trace" $S/$L.log | cut -c1-220 | tail -12
