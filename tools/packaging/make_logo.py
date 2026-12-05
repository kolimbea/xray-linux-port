#!/usr/bin/env python3
"""The X-Ray Native logo as vector art (after the design in xray-native-design.png).

Writes tools/packaging/xray-native.svg (the icon: an X of a silver and a copper chevron in a crosshair,
in a graphite tile with a copper rim) and tools/packaging/xray-native-wordmark.svg (the X with
"X-RAY NATIVE"). Everything is plain polygons and gradients, no fonts, masks or required filters: Qt's
SVG renderer (KDE icons) draws SVG Tiny only. The one filter, a grain over the tiles, is optional and
simply absent where unsupported.

  tools/packaging/make_logo.py     then render the PNGs:
  inkscape tools/packaging/xray-native.svg -w 256 -o tools/packaging/xray-native-256.png
  inkscape tools/packaging/xray-native-wordmark.svg -w 1460 -o docs/images/logo.png
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))

SILVER = ("#e4e1dc", "#a9a49e", "#7d7872")  # top, middle, bottom of the metal gradient
COPPER = ("#e7a663", "#c07a3c", "#8a4f22")
RIM = ("#d49a5c", "#7a4524", "#c98a4b")
GRAPHITE = ("#262321", "#141312", "#0b0a0a")


def pts(points, dx=0.0, dy=0.0, s=1.0):
    return " ".join(f"{x * s + dx:.2f},{y * s + dy:.2f}" for x, y in points)


def x_mark():
    """The two chevrons of the X in a 512 box (centre 256,256): the silver '>' on the left, and the copper
    '<' cut into its two arms by the silver one, a gap apart."""
    top, bottom, mid = 160.0, 352.0, 256.0
    outer, arm = 86.0, 86.0  # x of the outer edge at the top, horizontal width of an arm
    k = (512 - 2 * outer - arm) / (bottom - top)  # x per y along a diagonal
    h = mid - top
    a = outer + arm  # 172: inner x of the arms at the top
    silver = [(outer, top), (a, top), (a + h * k, mid), (a, bottom), (outer, bottom), (outer + h * k, mid)]
    # copper top arm: between the right diagonal's edges, cut along the silver arm's edge + gap
    gap = 14.0
    r_out, r_in = 512 - outer, 512 - a  # 426, 340
    t1 = (r_in - a - gap) / (2 * k)
    t2 = (r_out - a - gap) / (2 * k)
    upper = [(r_in, top), (r_out, top), (r_out - k * t2, top + t2), (r_in - k * t1, top + t1)]
    lower = [(x, 2 * mid - y) for x, y in upper]
    return silver, upper, lower


def defs(grain):
    g = ['<defs>']
    for name, (a, b, c) in (("silver", SILVER), ("copper", COPPER)):
        g.append(f'<linearGradient id="{name}" x1="0" y1="0" x2="0.35" y2="1">'
                 f'<stop offset="0" stop-color="{a}"/><stop offset="0.55" stop-color="{b}"/>'
                 f'<stop offset="1" stop-color="{c}"/></linearGradient>')
    g.append(f'<radialGradient id="tile" cx="0.45" cy="0.4" r="0.75"><stop offset="0" stop-color="{GRAPHITE[0]}"/>'
             f'<stop offset="0.6" stop-color="{GRAPHITE[1]}"/><stop offset="1" stop-color="{GRAPHITE[2]}"/></radialGradient>')
    g.append(f'<linearGradient id="rim" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{RIM[0]}"/>'
             f'<stop offset="0.5" stop-color="{RIM[1]}"/><stop offset="1" stop-color="{RIM[2]}"/></linearGradient>')
    if grain:
        # worn metal: fine noise as a darkening overlay (optional, ignored by SVG Tiny renderers)
        g.append('<filter id="grain" x="0" y="0" width="1" height="1">'
                 '<feTurbulence type="fractalNoise" baseFrequency="0.9" numOctaves="3" seed="7"/>'
                 '<feColorMatrix values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  0 0 0 -1.6 1.05"/>'
                 '<feComposite in2="SourceGraphic" operator="in"/></filter>')
    g.append('</defs>')
    return "".join(g)


def x_shapes(dx=0.0, dy=0.0, s=1.0, grain=True):
    silver, upper, lower = x_mark()
    out = []
    # a dark copy under the metal: the plates stand off the tile
    for p in (silver, upper, lower):
        out.append(f'<polygon points="{pts(p, dx + 3 * s, dy + 7 * s, s)}" fill="#000" fill-opacity="0.55"/>')
    out.append(f'<polygon points="{pts(silver, dx, dy, s)}" fill="url(#silver)"/>')
    for p in (upper, lower):
        out.append(f'<polygon points="{pts(p, dx, dy, s)}" fill="url(#copper)"/>')
    if grain:
        for p in (silver, upper, lower):
            out.append(f'<polygon points="{pts(p, dx, dy, s)}" fill="#3a3530" fill-opacity="0.35" filter="url(#grain)"/>')
    return "".join(out)


def icon():
    c = 256
    ticks = []
    for x1, y1, x2, y2 in ((c, 62, c, 132), (c, 380, c, 450), (62, c, 132, c), (380, c, 450, c)):
        ticks.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}"/>')
    return (
        '<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">'
        '<title>X-Ray Native</title>' + defs(True) +
        '<rect x="14" y="14" width="484" height="484" rx="70" fill="url(#tile)"/>'
        '<rect x="14" y="14" width="484" height="484" rx="70" fill="#4a4540" fill-opacity="0.25" filter="url(#grain)"/>'
        f'<g fill="none" stroke="#8c857e" stroke-opacity="0.45" stroke-width="5">'
        f'<circle cx="{c}" cy="{c}" r="166"/>' + "".join(ticks) + '</g>'
        + x_shapes() +
        '<rect x="14" y="14" width="484" height="484" rx="70" fill="none" stroke="url(#rim)" stroke-width="7"/>'
        '<rect x="20" y="20" width="472" height="472" rx="64" fill="none" stroke="#000" stroke-opacity="0.5" stroke-width="3"/>'
        '</svg>\n')


# Block letters with chamfers, cap height 100 (X-RAY) or 40 (NATIVE); (advance, [polygon, ...], holes)
BIG = {
    "X": (88, [[(0, 0), (27, 0), (44, 32), (61, 0), (88, 0), (59, 50), (88, 100), (61, 100), (44, 68), (27, 100),
                (0, 100), (29, 50)]]),
    "-": (40, [[(2, 42), (38, 42), (38, 60), (2, 60)]]),
    "R": (86, [[(0, 0), (64, 0), (82, 16), (82, 44), (67, 57), (86, 100), (60, 100), (43, 60), (24, 60), (24, 100),
                (0, 100)]], [[(24, 20), (54, 20), (58, 24), (58, 36), (54, 40), (24, 40)]]),
    "A": (90, [[(33, 0), (57, 0), (90, 100), (64, 100), (57, 80), (33, 80), (26, 100), (0, 100)]],
          [[(45, 24), (52, 60), (38, 60)]]),
    "Y": (88, [[(0, 0), (26, 0), (44, 36), (62, 0), (88, 0), (56, 60), (56, 100), (32, 100), (32, 60)]]),
}
SMALL = {
    "N": (34, [[(0, 0), (8, 0), (26, 25), (26, 0), (34, 0), (34, 40), (26, 40), (8, 15), (8, 40), (0, 40)]]),
    "A": (34, [[(13, 0), (21, 0), (34, 40), (26, 40), (23, 31), (11, 31), (8, 40), (0, 40)]],
          [[(17, 9), (21, 24), (13, 24)]]),
    "T": (32, [[(0, 0), (32, 0), (32, 7), (20, 7), (20, 40), (12, 40), (12, 7), (0, 7)]]),
    "I": (8, [[(0, 0), (8, 0), (8, 40), (0, 40)]]),
    "V": (34, [[(0, 0), (8, 0), (17, 29), (26, 0), (34, 0), (21, 40), (13, 40)]]),
    "E": (30, [[(0, 0), (30, 0), (30, 7), (8, 7), (8, 16), (26, 16), (26, 23), (8, 23), (8, 33), (30, 33), (30, 40),
                (0, 40)]]),
}


def text(word, font, x, y, gap, fill, shadow):
    out, cx = [], x
    for ch in word:
        adv, polys, *holes = font[ch]
        for p in polys:
            d = "M" + " L".join(f"{px + cx:.1f},{py + y:.1f}" for px, py in p) + " Z"
            if p is polys[0] and holes:
                # the counter of R and A: even-odd path of the outline and its hole
                d += "".join(" M" + " L".join(f"{px + cx:.1f},{py + y:.1f}" for px, py in h) + " Z" for h in holes[0])
            if shadow:
                out.append(f'<path d="{d}" fill="#000" fill-opacity="0.6" fill-rule="evenodd" transform="translate(2,5)"/>')
            out.append(f'<path d="{d}" fill="{fill}" fill-rule="evenodd"/>')
        cx += adv + gap
    return "".join(out), cx - gap


def width(word, font, gap):
    return sum(font[ch][0] for ch in word) + gap * (len(word) - 1)


def wordmark():
    s = 0.62  # the X mark at 62 %: it spans y 99..218
    mark = x_shapes(dx=-40, dy=-40, s=s)
    x0 = 300
    big, x1 = text("X-RAY", BIG, x0, 52, 12, "url(#silver)", True)
    sw = width("NATIVE", SMALL, 26)
    sx = x0 + (x1 - x0 - sw) / 2
    small, _ = text("NATIVE", SMALL, sx, 178, 26, "url(#copper)", False)
    line = '<rect x="{:.1f}" y="196" width="{:.1f}" height="4" fill="url(#copper)"/>'
    lines = line.format(x0 - 20, sx - 18 - (x0 - 20)) + line.format(sx + sw + 18, x1 + 20 - (sx + sw + 18))
    w = x1 + 40
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w:.0f}" height="260" viewBox="0 0 {w:.0f} 260">'
            '<title>X-Ray Native</title>' + defs(True) +
            f'<rect width="{w:.0f}" height="260" fill="#0c0b0b"/>' + mark + big + small + lines + '</svg>\n')


def main():
    for name, svg in (("xray-native.svg", icon()), ("xray-native-wordmark.svg", wordmark())):
        with open(os.path.join(HERE, name), "w") as f:
            f.write(svg)
        print(os.path.join(HERE, name))


if __name__ == "__main__":
    main()
