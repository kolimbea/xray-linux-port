#!/usr/bin/env python3
"""Contact sheet of matched views: tools/contact_sheet.py out.jpg dirA [dirB ...] — one column per dir, one row per
view file name present in the first dir (e.g. build/tmp/views_<tag>)."""
import sys, os
from PIL import Image, ImageDraw
out, dirs = sys.argv[1], sys.argv[2:]
names = sorted(f for f in os.listdir(dirs[0]) if f.endswith('.png'))
W, H = 480, 270
sheet = Image.new('RGB', (W * len(dirs), (H + 16) * len(names)), (20, 20, 20))
d = ImageDraw.Draw(sheet)
for r, n in enumerate(names):
    for c, dr in enumerate(dirs):
        p = os.path.join(dr, n)
        if os.path.exists(p):
            sheet.paste(Image.open(p).convert('RGB').resize((W, H)), (c * W, r * (H + 16) + 16))
        d.text((c * W + 4, r * (H + 16) + 2), f"{os.path.basename(dr.rstrip('/'))} {n}", fill=(255, 255, 0))
sheet.save(out, quality=85)
