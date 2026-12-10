#!/usr/bin/env python3
"""Compare two screenshot sets (same file names) for the regression check (tools/regress.sh).
   tools/imgdiff.py <reference-dir> <new-dir> [--limit-mean M] [--limit-blocks B] [--diff-dir D]
Per pair, on quarter-size copies: mean absolute difference (0-255, all channels) and the share of 8x8
blocks (32x32 at full size) whose mean difference exceeds 24, so a lost effect (black scope, missing fog or shadows) counts even when the rest of
the frame matches. One frame can be off by chance (an NPC walks in, a message pops up, the weather shifts),
a broken effect shows in most views of a level: a level fails when 3 or more of its views (files
<level>_<n>.png) are over a limit, or one view has more than 20 % of its blocks changed.
Measured on GAMMA (2026-12-10, limits mean 10, blocks 6 %): the same build twice: no view over; sun shadows off:
8 of 8 Cordon views over (mean 9-27, blocks 8-39 %). Exits 1 on a failed level or a missing file."""
import sys, os, argparse
import numpy as np
from PIL import Image

def load(p):
    # a quarter of the size (box filter): film grain, snow and noise of temporal effects average out,
    # a lost or changed effect does not
    im = Image.open(p).convert('RGB')
    im = im.resize((max(1, im.width // 4), max(1, im.height // 4)), Image.BOX)
    return np.asarray(im, dtype=np.int16)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('ref'); ap.add_argument('new')
    ap.add_argument('--limit-mean', type=float, default=10.0)
    ap.add_argument('--limit-blocks', type=float, default=0.06)
    ap.add_argument('--diff-dir')
    a = ap.parse_args()
    exts = ('.png', '.jpg', '.jpeg')
    ref = sorted(f for f in os.listdir(a.ref) if f.lower().endswith(exts))
    new = set(f for f in os.listdir(a.new) if f.lower().endswith(exts))
    if not ref:
        print('imgdiff: no screenshots in', a.ref); return 1
    bad = 0
    over_by_level = {}
    for f in ref:
        if f not in new:
            print('%-28s MISSING in new set' % f); bad += 1; continue
        x, y = load(os.path.join(a.ref, f)), load(os.path.join(a.new, f))
        if x.shape != y.shape:
            print('%-28s SIZE %s vs %s' % (f, x.shape[:2], y.shape[:2])); bad += 1; continue
        d = np.abs(x - y).mean(axis=2)
        h, w = (d.shape[0] // 8) * 8, (d.shape[1] // 8) * 8
        blocks = d[:h, :w].reshape(h // 8, 8, w // 8, 8).mean(axis=(1, 3))
        share = float((blocks > 24).mean())
        mean = float(d.mean())
        over = mean > a.limit_mean or share > a.limit_blocks
        level = f.rsplit('_', 1)[0]
        over_by_level[level] = over_by_level.get(level, 0) + over
        if share > 0.20:
            bad += 1
        print('%-28s mean %5.2f  blocks %5.1f %%  %s' % (f, mean, share * 100, 'OVER' if over else 'ok'))
        if a.diff_dir and over:
            os.makedirs(a.diff_dir, exist_ok=True)
            Image.fromarray(np.clip(d * 4, 0, 255).astype(np.uint8)).save(os.path.join(a.diff_dir, f + '.diff.png'))
    for f in sorted(new - set(ref)):
        print('%-28s new (no reference)' % f)
    for level, n in sorted(over_by_level.items()):
        if n >= 3:
            bad += 1
        print('imgdiff: %s: %d views over the limits%s' % (level, n, ' -> FAILED' if n >= 3 else ''))
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
