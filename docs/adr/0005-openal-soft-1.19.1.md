# ADR 0005: ship OpenAL Soft 1.19.1, the Windows engine's version

Status: accepted (2026-12-06, the user's choice)

## Context
A tester with Spatial Audio Rework heard indoor gunshots drowned out, fine under Proton. The Windows
Anomaly/GAMMA engine loads OpenAL Soft 1.19.1 (`anomaly/bin/soft_oal.dll`); the port shipped Debian 13's
1.24.2. A loopback render of the same gunshot with the mod's EAX reverb presets (same calls as xrSound)
gives the same direct sound in both versions, but 1.24 normalises the late reverb's energy over the decay
time: the reverb is 6-11 dB louder for the mod's room presets (decay 1.4-3.8 s), +32-44 dB at 0.3 s,
+2-3 dB at 12 s; early reflections +3.7 dB. `alsoft.ini` makes no difference.

## Decision
Build OpenAL Soft 1.19.1 from the pinned source (tools/fetch_deps.sh) in the Debian 13 container
(tools/packaging/build_portable.sh, `-fcommon`, PulseAudio and ALSA backends) and ship it in lib/
instead of the distribution's.

## Alternatives
Compensating in the engine (scale late/reflection gains by a fitted curve before 1.24): keeps a current
library, but only approximates 1.19.1 and every mod's presets were tuned on 1.19.1.

## Consequences
Sound matches the Windows engine. The library is from 2018: no newer fixes; PipeWire through its
PulseAudio server. Development builds still use the system library unless LD_LIBRARY_PATH points at
build/portable/openal/lib.
