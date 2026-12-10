#!/usr/bin/env python3
# Per-variant frame and GPU medians of an in-run A/B log (XR_VK_AB=1: the variant flips every stats window).
# Usage: XR_VK_AB=1 LTX=user_bench_cpuw.ltx tools/run_level.sh 40 900; tools/ab_frames.py <log>
# CPU-bound (windowed 640x360) runs resolve ~0.1 ms; separate runs on this laptop vary by ~1 ms.
# user_bench_cpuw.ltx (not tracked) = user_bench.ltx with vid_mode 640x360 and "rs_screenmode windowed".
import re,sys
# per-variant medians of frame and GPU ms from an XR_VK_AB log (first 2 windows of each variant skipped)
for fn in sys.argv[1:]:
    res={'A':[],'B':[]}; last=None
    for l in open(fn,errors='ignore'):
        m=re.search(r'vk stats: ([0-9.]+) ms/frame.*GPU ([0-9.]+) ms.* (\d{4,}) draws', l)
        if m: last=(float(m.group(1)),float(m.group(2)))
        m=re.search(r'ran variant ([AB])', l)
        if m and last: res[m.group(1)].append(last); last=None
    for k in 'AB':
        v=res[k][2:]
        if not v: print(k,'none'); continue
        f=sorted(x[0] for x in v); g=sorted(x[1] for x in v)
        print('%s: frame median %.2f mean %.2f, GPU median %.2f (%d windows)'%(k,f[len(f)//2],sum(f)/len(f),g[len(g)//2],len(v)))
