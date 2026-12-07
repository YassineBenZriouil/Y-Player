"""Draw the Y-Player mark and every app icon generated from it (identity ADR in context/DECISIONS.md).

    python scripts/make_icon.py

The mark: a play triangle cut into three facets by an upright "Y" (the cuts are the letter, the
facets are lit from above: white, light grey, mid grey) on a near-black rounded tile. Monochrome,
per the YBZ Design System; a logo follows its own rules but stays in the system's greys.

Writes, all under app/resources/:
    y-player.svg                     master, full-bleed tile (Windows, Linux, the runtime window icon)
    y-player.png                     1024 px render of the master
    y-player.ico                     16..256 px, PNG entries (y-player.rc)
    y-player.icns                    macOS Big Sur grid: 824/1024 tile, transparent margin (iconutil)
    y-player-macos.png               1024 px of the padded macOS tile (runtime Dock icon when unbundled)
    hicolor/<n>x<n>/apps/y-player.png  Linux icon theme set (also the qrc window icon sizes)

Geometry is generated here and drawn as plain filled polygons (no masks, clip paths, filters or
text), so resvg, librsvg and QtSvg all render the SVG the same. ui/WelcomeView.cpp draws the same
mark with QPainterPath from the same numbers (kMark* constants there): change both together.

Rasterising needs resvg (a wheel, no system libraries):
    python3 -m venv /tmp/yp-venv && /tmp/yp-venv/bin/pip install resvg-py
    /tmp/yp-venv/bin/python scripts/make_icon.py
The outputs are committed, so building Y-Player never needs this script. macOS only for the .icns
(iconutil); elsewhere it skips that file and says so.
"""

import math
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "app" / "resources"

CANVAS = 1024.0

# Tile (full-bleed master): a rounded square with a hairline edge so it holds on a black Dock/taskbar.
TILE_MARGIN = 32.0
TILE_RADIUS = 0.2237  # fraction of the tile side (Apple's app-icon corner)
TILE = "#0b0b0c"
TILE_EDGE = "#2c2c2e"
TILE_EDGE_WIDTH = 4.0

# macOS Big Sur grid: 824 px body centred in 1024, transparent margin.
MAC_BODY = 824.0

# The mark, in fractions of the tile side (WelcomeView.cpp: kMark*).
MARK_HEIGHT = 0.60     # triangle height
MARK_RATIO = 0.92      # triangle width / height (a little blunter than equilateral)
MARK_SHIFT = 0.06      # optical shift right, fraction of the triangle width
MARK_CORNER = 0.065    # corner radius of the triangle
JUNCTION_X = 0.05      # Y junction, from the triangle's centroid
JUNCTION_Y = -0.04
SEAM = 0.042           # width of the Y cut
ARM_TILT = 10.0        # degrees the arms open past the top-left corner
FACETS = ("#ffffff", "#d8d8dc", "#8a8a8e")  # top, right (apex), left: lit from above

# Sizes up to 32 px get a small-size cut (hinting by hand): a bigger mark, a wider cut and a lighter
# left facet, so the Y and the triangle survive a 16 px title bar.
SMALL_MAX = 32
SMALL = {"height": 0.68, "seam": 0.085, "facets": ("#ffffff", "#e5e5ea", "#a1a1a6")}

ICO_SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
HICOLOR_SIZES = [16, 24, 32, 48, 64, 128, 256, 512]
ICNS = [(16, 1), (16, 2), (32, 1), (32, 2), (128, 1), (128, 2), (256, 1), (256, 2), (512, 1), (512, 2)]


# ------------------------------------------------------------------ geometry (unit square 0..1)

def triangle(h=MARK_HEIGHT):
    w = h * MARK_RATIO
    cx = 0.5 + w * MARK_SHIFT
    left, right = cx - w / 2, cx + w / 2
    pts = [(left, 0.5 - h / 2), (right, 0.5), (left, 0.5 + h / 2)]
    junction = ((2 * left + right) / 3 + JUNCTION_X, 0.5 + JUNCTION_Y)
    return pts, junction


def rounded_polygon(pts, radius, steps=24):
    """Polygon with every corner replaced by a circular arc, flattened to points."""
    out = []
    n = len(pts)
    for i in range(n):
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        u1 = _unit(p0[0] - p1[0], p0[1] - p1[1])
        u2 = _unit(p2[0] - p1[0], p2[1] - p1[1])
        angle = math.acos(max(-1.0, min(1.0, u1[0] * u2[0] + u1[1] * u2[1])))
        t = radius / math.tan(angle / 2)
        a = (p1[0] + u1[0] * t, p1[1] + u1[1] * t)
        b = (p1[0] + u2[0] * t, p1[1] + u2[1] * t)
        bis = _unit(u1[0] + u2[0], u1[1] + u2[1])
        d = radius / math.sin(angle / 2)
        c = (p1[0] + bis[0] * d, p1[1] + bis[1] * d)
        a0 = math.atan2(a[1] - c[1], a[0] - c[0])
        a1 = math.atan2(b[1] - c[1], b[0] - c[0])
        sweep = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
        for k in range(steps + 1):
            th = a0 + sweep * k / steps
            out.append((c[0] + radius * math.cos(th), c[1] + radius * math.sin(th)))
    return out


def _unit(x, y):
    length = math.hypot(x, y)
    return (x / length, y / length)


def _clip(poly, a, b):
    """Sutherland-Hodgman: keep the part of poly left of the directed line a->b (y down: clockwise side)."""
    def inside(p):
        return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) >= 0

    def cross(p, q):
        x1, y1, x2, y2 = p[0], p[1], q[0], q[1]
        x3, y3, x4, y4 = a[0], a[1], b[0], b[1]
        den = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
        t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / den
        return (x1 + t * (x2 - x1), y1 + t * (y2 - y1))

    out = []
    for i, cur in enumerate(poly):
        prev = poly[i - 1]
        if inside(cur):
            if not inside(prev):
                out.append(cross(prev, cur))
            out.append(cur)
        elif inside(prev):
            out.append(cross(prev, cur))
    return out


def facets(height=MARK_HEIGHT, seam=SEAM):
    """The three facets as polygons in the unit square: top, right, left."""
    pts, g = triangle(height)
    body = rounded_polygon(pts, MARK_CORNER * height / MARK_HEIGHT)
    # The left arm aims at the top-left corner, tilted ARM_TILT degrees flatter so it leaves through
    # the straight left edge (no needle point in the corner); the right arm mirrors it.
    corner = _unit(pts[0][0] - g[0], pts[0][1] - g[1])
    tilt = math.atan2(-corner[0], -corner[1]) + math.radians(ARM_TILT)
    up_left = (-math.sin(tilt), -math.cos(tilt))
    up_right = (-up_left[0], up_left[1])
    down = (0.0, 1.0)
    half = seam / 2

    def ray_side(direction, sign):
        # Line parallel to the ray from g along `direction`, offset by half a seam to one side.
        n = (-direction[1] * sign, direction[0] * sign)
        o = (g[0] + n[0] * half, g[1] + n[1] * half)
        return o, (o[0] + direction[0], o[1] + direction[1])

    def wedge(ray_a, ray_b):
        # Region swept clockwise (screen coords) from ray_a to ray_b, both edges pulled in by half a seam.
        poly = body
        a0, a1 = ray_side(ray_a, +1)
        poly = _clip(poly, a0, a1)
        b0, b1 = ray_side(ray_b, -1)
        poly = _clip(poly, b1, b0)
        return poly

    return [wedge(up_left, up_right), wedge(up_right, down), wedge(down, up_left)]


# ------------------------------------------------------------------ SVG

def _rr_path(x, y, size, r):
    return (f"M{x + r:.2f},{y:.2f} H{x + size - r:.2f} A{r:.2f},{r:.2f} 0 0 1 {x + size:.2f},{y + r:.2f} "
            f"V{y + size - r:.2f} A{r:.2f},{r:.2f} 0 0 1 {x + size - r:.2f},{y + size:.2f} H{x + r:.2f} "
            f"A{r:.2f},{r:.2f} 0 0 1 {x:.2f},{y + size - r:.2f} V{y + r:.2f} A{r:.2f},{r:.2f} 0 0 1 {x + r:.2f},{y:.2f} Z")


def tile_svg(origin, side, small=False):
    """Tile + edge + mark, for a tile of `side` px whose top-left corner is at (origin, origin)."""
    r = side * TILE_RADIUS
    e = TILE_EDGE_WIDTH * side / (CANVAS - 2 * TILE_MARGIN)
    parts = [
        f'<path d="{_rr_path(origin, origin, side, r)}" fill="{TILE}"/>',
        # Hairline edge as an even-odd ring: a filled shape, so every renderer agrees.
        f'<path fill-rule="evenodd" fill="{TILE_EDGE}" d="{_rr_path(origin, origin, side, r)} '
        f'{_rr_path(origin + e, origin + e, side - 2 * e, r - e)}"/>',
    ]
    shapes = facets(SMALL["height"], SMALL["seam"]) if small else facets()
    for poly, colour in zip(shapes, SMALL["facets"] if small else FACETS):
        d = "M" + " L".join(f"{origin + x * side:.2f},{origin + y * side:.2f}" for x, y in poly) + " Z"
        parts.append(f'<path d="{d}" fill="{colour}"/>')
    return "".join(parts)


def svg(origin, side, small=False):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">'
            f'<title>Y-Player</title>{tile_svg(origin, side, small)}</svg>\n')


MASTER = svg(TILE_MARGIN, CANVAS - 2 * TILE_MARGIN)
MASTER_SMALL = svg(TILE_MARGIN, CANVAS - 2 * TILE_MARGIN, small=True)
MACOS = svg((CANVAS - MAC_BODY) / 2, MAC_BODY)
MACOS_SMALL = svg((CANVAS - MAC_BODY) / 2, MAC_BODY, small=True)


def master(size):
    return MASTER_SMALL if size <= SMALL_MAX else MASTER


def macos(size):
    return MACOS_SMALL if size <= SMALL_MAX else MACOS


# ------------------------------------------------------------------ raster outputs

def renderer():
    try:
        import resvg_py  # noqa: PLC0415
    except ImportError:
        sys.exit("make_icon.py needs resvg: python3 -m venv /tmp/yp-venv && /tmp/yp-venv/bin/pip install resvg-py, "
                 "then run it with /tmp/yp-venv/bin/python")

    def render(source, size):
        return bytes(resvg_py.svg_to_bytes(svg_string=source, width=size, height=size))

    return render


def ico(images):
    head = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries, blobs = b"", b""
    for size, data in images:
        dim = 0 if size >= 256 else size  # 0 means 256 in the ICO directory
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset + len(blobs))
        blobs += data
    return head + entries + blobs


def main():
    render = renderer()
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "y-player.svg").write_text(MASTER, encoding="utf-8")
    (OUT / "y-player.png").write_bytes(render(MASTER, 1024))
    (OUT / "y-player-macos.png").write_bytes(render(MACOS, 1024))
    (OUT / "y-player.ico").write_bytes(ico([(s, render(master(s), s)) for s in ICO_SIZES]))
    for s in HICOLOR_SIZES:
        target = OUT / "hicolor" / f"{s}x{s}" / "apps" / "y-player.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(render(master(s), s))
    scalable = OUT / "hicolor" / "scalable" / "apps" / "y-player.svg"
    scalable.parent.mkdir(parents=True, exist_ok=True)
    scalable.write_text(MASTER, encoding="utf-8")

    if shutil.which("iconutil"):
        with tempfile.TemporaryDirectory() as tmp:
            iconset = Path(tmp) / "y-player.iconset"
            iconset.mkdir()
            for size, scale in ICNS:
                name = f"icon_{size}x{size}{'@2x' if scale == 2 else ''}.png"
                (iconset / name).write_bytes(render(macos(size * scale), size * scale))
            subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", str(OUT / "y-player.icns")], check=True)
    else:
        print("iconutil not found (macOS only): y-player.icns left unchanged")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
