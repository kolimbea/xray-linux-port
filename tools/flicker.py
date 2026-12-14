import sys, glob, numpy as np
from PIL import Image
for d in sys.argv[1:]:
    fs = sorted(glob.glob(d + "/*"))
    ims = [np.asarray(Image.open(f).convert("L"), dtype=np.int16) for f in fs]
    diffs = [np.abs(a - b) for a, b in zip(ims, ims[1:])]
    big = [int((x > 40).sum()) for x in diffs]  # pixels that changed a lot between consecutive frames
    print(d.split("_")[-1], len(fs), "px>40 per pair:", big, "max", max(big) if big else None)
