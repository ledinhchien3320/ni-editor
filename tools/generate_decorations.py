#!/usr/bin/env python3
"""Generates the original, parametric SVG ornaments used by NI Editor (assets/decorations)."""
import json, math, os, random

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "decorations")
random.seed(7)
items = []

def f(x):
    return f"{x:.2f}".rstrip("0").rstrip(".")

def save(id_, group, w, h, body):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {f(w)} {f(h)}" width="{f(w)}" height="{f(h)}" '
           f'color="#000000">{body}</svg>\n')
    open(os.path.join(OUT, id_ + ".svg"), "w").write(svg)
    items.append({"id": id_, "group": group, "aspect": round(w / h, 4)})

S = 'fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"'
F = 'fill="currentColor" stroke="none"'

def leaf(x, y, ang, length, width):
    ca, sa = math.cos(ang), math.sin(ang)
    tx, ty = x + ca * length, y + sa * length
    mx, my = x + ca * length * 0.5, y + sa * length * 0.5
    nx, ny = -sa * width, ca * width
    return (f'<path {F} d="M{f(x)} {f(y)} Q{f(mx + nx)} {f(my + ny)} {f(tx)} {f(ty)} '
            f'Q{f(mx - nx)} {f(my - ny)} {f(x)} {f(y)}Z"/>')

def quad_point(p0, p1, p2, t):
    return ((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
            (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1])

def quad_tangent(p0, p1, p2, t):
    return (2 * (1 - t) * (p1[0] - p0[0]) + 2 * t * (p2[0] - p1[0]),
            2 * (1 - t) * (p1[1] - p0[1]) + 2 * t * (p2[1] - p1[1]))

def sprig(p0, p1, p2, n, leaf_len, leaf_w, spread=0.9, stroke=2.0, round_leaves=False, tip=True):
    body = [f'<path {S} stroke-width="{f(stroke)}" d="M{f(p0[0])} {f(p0[1])} Q{f(p1[0])} {f(p1[1])} {f(p2[0])} {f(p2[1])}"/>']
    for i in range(n):
        t = 0.12 + 0.8 * i / max(1, n - 1)
        x, y = quad_point(p0, p1, p2, t)
        dx, dy = quad_tangent(p0, p1, p2, t)
        a = math.atan2(dy, dx)
        side = 1 if i % 2 == 0 else -1
        scale = 1.0 - 0.35 * t
        if round_leaves:
            r = leaf_w * scale
            ox, oy = x + math.cos(a + side * spread) * r * 1.4, y + math.sin(a + side * spread) * r * 1.4
            body.append(f'<circle {F} cx="{f(ox)}" cy="{f(oy)}" r="{f(r)}"/>')
        else:
            body.append(leaf(x, y, a + side * spread, leaf_len * scale, leaf_w * scale))
    if tip:
        dx, dy = quad_tangent(p0, p1, p2, 1.0)
        body.append(leaf(p2[0], p2[1], math.atan2(dy, dx), leaf_len * 0.7, leaf_w * 0.7))
    return "".join(body)

def heart_path(cx, cy, s):
    return (f'M{f(cx)} {f(cy + s * 0.9)} C{f(cx - s * 1.2)} {f(cy + s * 0.1)} {f(cx - s * 0.9)} {f(cy - s * 0.9)} '
            f'{f(cx)} {f(cy - s * 0.35)} C{f(cx + s * 0.9)} {f(cy - s * 0.9)} {f(cx + s * 1.2)} {f(cy + s * 0.1)} '
            f'{f(cx)} {f(cy + s * 0.9)}Z')

def star4(cx, cy, r, inner=0.28):
    pts = []
    for i in range(8):
        a = -math.pi / 2 + i * math.pi / 4
        rr = r if i % 2 == 0 else r * inner
        pts.append(f"{f(cx + math.cos(a) * rr)},{f(cy + math.sin(a) * rr)}")
    return f'<polygon {F} points="{" ".join(pts)}"/>'

def flourish(cx, cy, w, h, curl):
    # symmetric S-curves leaving the center
    d = []
    for sgn in (1, -1):
        x1 = cx + sgn * w * 0.18
        x2 = cx + sgn * w * 0.32
        x3 = cx + sgn * w * 0.48
        d.append(f"M{f(cx + sgn * 6)} {f(cy)} C{f(x1)} {f(cy - h * curl)} {f(x2)} {f(cy + h * curl)} {f(x3)} {f(cy)}")
        d.append(f"M{f(x2)} {f(cy + h * curl * 0.4)} q{f(sgn * 10)} {f(-h * 0.5)} {f(sgn * 22)} {f(-h * 0.15)}")
    return f'<path {S} stroke-width="2" d="{" ".join(d)}"/>'

def main():
    os.makedirs(OUT, exist_ok=True)
    for fn in os.listdir(OUT):
        if fn.endswith(".svg"):
            os.remove(os.path.join(OUT, fn))
    W, H, cy = 400, 40, 20
    # ---- dividers (14)
    save("divider-01", "divider", W, H, f'<line {S} stroke-width="1.5" x1="10" y1="{cy}" x2="390" y2="{cy}"/>')
    save("divider-02", "divider", W, H, f'<line {S} stroke-width="1.5" x1="30" y1="{cy}" x2="370" y2="{cy}"/><circle {F} cx="20" cy="{cy}" r="4"/><circle {F} cx="380" cy="{cy}" r="4"/>')
    save("divider-03", "divider", W, H, f'<line {S} stroke-width="1.5" x1="10" y1="{cy}" x2="185" y2="{cy}"/><line {S} stroke-width="1.5" x1="215" y1="{cy}" x2="390" y2="{cy}"/><polygon {F} points="200,10 210,20 200,30 190,20"/>')
    save("divider-04", "divider", W, H, f'<line {S} stroke-width="1.2" x1="10" y1="{cy}" x2="180" y2="{cy}"/><line {S} stroke-width="1.2" x1="220" y1="{cy}" x2="390" y2="{cy}"/><path {F} d="{heart_path(200, cy, 11)}"/>')
    save("divider-05", "divider", W, H, f'<line {S} stroke-width="1" x1="20" y1="{cy - 3}" x2="380" y2="{cy - 3}"/><line {S} stroke-width="1" x1="20" y1="{cy + 3}" x2="380" y2="{cy + 3}"/>')
    save("divider-06", "divider", W, H, "".join(f'<circle {F} cx="{x}" cy="{cy}" r="{r}"/>' for x, r in [(170, 2.5), (185, 3.5), (200, 5), (215, 3.5), (230, 2.5)]) + f'<line {S} stroke-width="1.2" x1="20" y1="{cy}" x2="155" y2="{cy}"/><line {S} stroke-width="1.2" x1="245" y1="{cy}" x2="380" y2="{cy}"/>')
    save("divider-07", "divider", W, H, flourish(200, cy, W, 14, 0.9) + f'<circle {F} cx="200" cy="{cy}" r="4"/>')
    save("divider-08", "divider", W, H, flourish(200, cy, W, 12, 0.6) + '<polygon fill="currentColor" points="200,13 207,20 200,27 193,20"/>')
    save("divider-09", "divider", W, H, f'<line {S} stroke-width="1.2" x1="20" y1="{cy}" x2="160" y2="{cy}"/><line {S} stroke-width="1.2" x1="240" y1="{cy}" x2="380" y2="{cy}"/>' + leaf(200, cy, math.pi * 0.85, 34, 7) + leaf(200, cy, math.pi * 0.15, 34, 7) + f'<circle {F} cx="200" cy="{cy}" r="3"/>')
    save("divider-10", "divider", W, H, "".join(f'<circle {F} cx="{20 + i * 20}" cy="{cy}" r="1.8"/>' for i in range(19)))
    save("divider-11", "divider", W, H, f'<path {S} stroke-width="1.5" d="M20 {cy} Q110 {cy - 14} 200 {cy} T380 {cy}"/>' + star4(200, cy, 9))
    save("divider-12", "divider", W, H, f'<line {S} stroke-width="1" x1="20" y1="{cy}" x2="380" y2="{cy}"/>' + "".join(star4(x, cy, r) for x, r in [(185, 5), (200, 10), (215, 5)]))
    save("divider-13", "divider", W, H, sprig((200, cy), (260, cy - 8), (370, cy), 7, 16, 4.5, 0.7, 1.4) + sprig((200, cy), (140, cy - 8), (30, cy), 7, 16, 4.5, 0.7, 1.4))
    save("divider-14", "divider", W, H, f'<line {S} stroke-width="1.2" x1="20" y1="{cy}" x2="165" y2="{cy}"/><line {S} stroke-width="1.2" x1="235" y1="{cy}" x2="380" y2="{cy}"/><circle {S} stroke-width="1.5" cx="192" cy="{cy}" r="9"/><circle {S} stroke-width="1.5" cx="208" cy="{cy}" r="9"/>')
    # ---- corners (8)
    C = 200
    save("corner-01", "corner", C, C, f'<path {S} stroke-width="2" d="M10 190 V10 H190"/><circle {F} cx="10" cy="10" r="5"/>')
    save("corner-02", "corner", C, C, f'<path {S} stroke-width="1.5" d="M10 190 V10 H190 M22 190 V22 H190"/>')
    save("corner-03", "corner", C, C, f'<path {S} stroke-width="2" d="M10 180 V40 Q10 10 40 10 H180"/><path {S} stroke-width="1.5" d="M40 10 Q40 40 10 40"/>')
    save("corner-04", "corner", C, C, sprig((14, 14), (30, 90), (20, 186), 8, 22, 6, 0.8, 1.6) + sprig((14, 14), (90, 30), (186, 20), 8, 22, 6, 0.8, 1.6))
    save("corner-05", "corner", C, C, f'<path {S} stroke-width="2" d="M10 190 V30 Q10 10 30 10 H190"/><path {S} stroke-width="1.5" d="M30 60 C30 30 60 30 60 60 C60 80 40 80 40 66"/>' + f'<circle {F} cx="40" cy="40" r="3"/>')
    save("corner-06", "corner", C, C, "".join(f'<circle {F} cx="{10 + i * 14}" cy="10" r="{3 - i * 0.12}"/><circle {F} cx="10" cy="{10 + i * 14}" r="{3 - i * 0.12}"/>' for i in range(13)))
    save("corner-07", "corner", C, C, f'<path {S} stroke-width="1.5" d="M10 190 V10 H190"/>' + star4(10, 10, 14) + star4(46, 46, 6))
    save("corner-08", "corner", C, C, f'<path {S} stroke-width="1.8" d="M10 150 C10 60 60 10 150 10"/><path {S} stroke-width="1.2" d="M26 150 C26 72 72 26 150 26"/>' + leaf(150, 10, 0, 30, 6) + leaf(10, 150, math.pi / 2, 30, 6))
    # ---- frames (9)
    FW, FH = 300, 400
    save("frame-01", "frame", FW, FH, f'<rect {S} stroke-width="2" x="6" y="6" width="288" height="388"/>')
    save("frame-02", "frame", FW, FH, f'<rect {S} stroke-width="1.5" x="6" y="6" width="288" height="388"/><rect {S} stroke-width="1" x="16" y="16" width="268" height="368"/>')
    save("frame-03", "frame", FW, FH, f'<rect {S} stroke-width="2" x="6" y="6" width="288" height="388" rx="24"/>')
    save("frame-04", "frame", FW, FH, f'<path {S} stroke-width="2" d="M6 394 V150 A144 144 0 0 1 294 150 V394 Z"/>')
    save("frame-05", "frame", FW, FH, f'<ellipse {S} stroke-width="2" cx="150" cy="200" rx="144" ry="194"/>')
    save("frame-06", "frame", 400, 400, f'<circle {S} stroke-width="2" cx="200" cy="200" r="194"/><circle {S} stroke-width="1" cx="200" cy="200" r="182"/>')
    save("frame-07", "frame", FW, FH, f'<path {S} stroke-width="2" d="M30 6 H270 L294 30 V370 L270 394 H30 L6 370 V30 Z"/>')
    save("frame-08", "frame", FW, FH, f'<rect {S} stroke-width="4" stroke-dasharray="0.1 10" x="6" y="6" width="288" height="388"/>')
    save("frame-09", "frame", FW, FH, f'<rect {S} stroke-width="1.5" x="14" y="14" width="272" height="372"/>' + "".join(f'<polygon {F} points="{x},{y - 10} {x + 10},{y} {x},{y + 10} {x - 10},{y}"/>' for x, y in [(14, 14), (286, 14), (14, 386), (286, 386)]))
    # ---- floral (12)
    save("floral-01", "floral", 300, 120, sprig((10, 100), (150, 10), (290, 60), 11, 34, 9))
    save("floral-02", "floral", 300, 120, sprig((10, 60), (150, 20), (290, 60), 13, 26, 7, 0.6))
    save("floral-03", "floral", 300, 120, sprig((10, 90), (140, 40), (290, 70), 10, 14, 9, 1.0, 1.5, round_leaves=True, tip=False))
    save("floral-04", "floral", 200, 300, sprig((100, 290), (60, 150), (110, 10), 12, 40, 10))
    save("floral-05", "floral", 300, 300, sprig((150, 290), (20, 200), (60, 30), 12, 30, 8) + sprig((150, 290), (280, 200), (240, 30), 12, 30, 8))
    save("floral-06", "floral", 300, 150, sprig((150, 140), (60, 120), (10, 30), 8, 28, 8, 0.9) + sprig((150, 140), (240, 120), (290, 30), 8, 28, 8, 0.9) + '<circle fill="currentColor" cx="150" cy="140" r="6"/>')
    save("floral-07", "floral", 300, 100, sprig((10, 50), (150, 50), (290, 50), 17, 22, 5, 0.45, 1.4))
    save("floral-08", "floral", 300, 120, sprig((10, 110), (100, 0), (290, 40), 9, 12, 8, 1.1, 1.3, round_leaves=True) + sprig((120, 40), (180, 90), (250, 100), 5, 20, 6, 0.8, 1.2))
    save("floral-09", "floral", 200, 200, "".join(leaf(100, 100, a * math.pi / 3, 80, 16) for a in range(6)) + '<circle fill="currentColor" cx="100" cy="100" r="10"/>')
    save("floral-10", "floral", 200, 200, "".join(leaf(100, 100, a * math.pi / 4 + 0.39, 70, 20) for a in range(8)) + '<circle fill="none" stroke="currentColor" stroke-width="3" cx="100" cy="100" r="14"/>')
    save("floral-11", "floral", 300, 140, sprig((20, 120), (120, 120), (200, 30), 7, 30, 9) + sprig((60, 125), (200, 135), (285, 70), 7, 26, 8))
    save("floral-12", "floral", 120, 300, sprig((60, 295), (95, 150), (55, 5), 15, 24, 6, 0.55, 1.3))
    # ---- hearts (5)
    save("heart-01", "heart", 100, 100, f'<path {S} stroke-width="3" d="{heart_path(50, 52, 40)}"/>')
    save("heart-02", "heart", 100, 100, f'<path {F} d="{heart_path(50, 52, 40)}"/>')
    save("heart-03", "heart", 160, 100, f'<path {S} stroke-width="3" d="{heart_path(60, 52, 36)}"/><path {S} stroke-width="3" d="{heart_path(100, 52, 36)}"/>')
    save("heart-04", "heart", 300, 100, f'<path {S} stroke-width="2" d="M10 58 H112 M188 58 H290"/><path {S} stroke-width="2.5" d="{heart_path(150, 55, 34)}"/>')
    save("heart-05", "heart", 140, 100, f'<path {F} d="{heart_path(48, 50, 34)}"/><path {S} stroke-width="3" d="{heart_path(92, 50, 34)}"/>')
    # ---- rings (3)
    save("ring-01", "ring", 200, 120, f'<circle {S} stroke-width="5" cx="75" cy="66" r="44"/><circle {S} stroke-width="5" cx="125" cy="66" r="44"/>')
    save("ring-02", "ring", 200, 140, f'<circle {S} stroke-width="5" cx="75" cy="80" r="44"/><circle {S} stroke-width="5" cx="125" cy="80" r="44"/><polygon {F} points="125,10 138,24 125,40 112,24"/>')
    save("ring-03", "ring", 200, 120, f'<ellipse {S} stroke-width="4" cx="80" cy="64" rx="48" ry="36"/><ellipse {S} stroke-width="4" cx="120" cy="56" rx="48" ry="36"/>' + star4(170, 18, 10))
    # ---- monogram frames (7)
    save("monogram-01", "monogram", 300, 300, f'<circle {S} stroke-width="2" cx="150" cy="150" r="140"/><circle {S} stroke-width="1" cx="150" cy="150" r="128"/>')
    save("monogram-02", "monogram", 300, 300, f'<polygon {S} stroke-width="2" points="150,8 292,150 150,292 8,150"/><polygon {S} stroke-width="1" points="150,24 276,150 150,276 24,150"/>')
    save("monogram-03", "monogram", 300, 300, sprig((150, 285), (20, 250), (40, 60), 12, 30, 8, 0.8) + sprig((150, 285), (280, 250), (260, 60), 12, 30, 8, 0.8))
    hexpts = " ".join(f"{f(150 + 140 * math.cos(math.pi / 6 + i * math.pi / 3))},{f(150 + 140 * math.sin(math.pi / 6 + i * math.pi / 3))}" for i in range(6))
    save("monogram-04", "monogram", 300, 300, f'<polygon {S} stroke-width="2" points="{hexpts}"/>')
    scallop = []
    for i in range(24):
        a0, a1 = i * 2 * math.pi / 24, (i + 1) * 2 * math.pi / 24
        x0, y0 = 150 + 130 * math.cos(a0), 150 + 130 * math.sin(a0)
        x1, y1 = 150 + 130 * math.cos(a1), 150 + 130 * math.sin(a1)
        am = (a0 + a1) / 2
        start = f"M{f(x0)} {f(y0)} " if i == 0 else ""
        scallop.append(f"{start}Q{f(150 + 150 * math.cos(am))} {f(150 + 150 * math.sin(am))} {f(x1)} {f(y1)}")
    save("monogram-05", "monogram", 300, 300, f'<path {S} stroke-width="2" d="{" ".join(scallop)}Z"/>')
    save("monogram-06", "monogram", 300, 360, f'<path {S} stroke-width="2" d="M10 350 V150 A140 140 0 0 1 290 150 V350 Z"/>' + star4(150, 40, 10))
    save("monogram-07", "monogram", 300, 300, f'<circle {S} stroke-width="1.5" cx="150" cy="150" r="120"/>' + sprig((150, 280), (60, 280), (20, 170), 7, 22, 6, 0.8, 1.4) + sprig((150, 280), (240, 280), (280, 170), 7, 22, 6, 0.8, 1.4))
    # ---- sparkles (5)
    save("sparkle-01", "sparkle", 100, 100, star4(50, 50, 44))
    save("sparkle-02", "sparkle", 160, 120, star4(60, 64, 46) + star4(128, 30, 20) + star4(126, 96, 12))
    save("sparkle-03", "sparkle", 200, 60, "".join(star4(20 + i * 40, 30, 16 if i % 2 == 0 else 9) for i in range(5)))
    save("sparkle-04", "sparkle", 120, 120, star4(60, 60, 52, 0.18) + f'<circle {F} cx="60" cy="60" r="4"/>')
    random.seed(3)
    save("sparkle-05", "sparkle", 300, 200, "".join(star4(random.uniform(15, 285), random.uniform(15, 185), random.uniform(4, 14)) for _ in range(14)))
    json.dump(items, open(os.path.join(OUT, "index.json"), "w"), indent=1)
    from collections import Counter
    print(len(items), Counter(i["group"] for i in items))

main()
