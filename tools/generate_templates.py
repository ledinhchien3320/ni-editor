#!/usr/bin/env python3
"""Generates the NI Editor template library (assets/templates/{text,collage,social,album}).

All layouts are original and produced by deterministic recipes. Coordinates are normalized
(0..1) to the page canvas — or, for text decor, to the decor's own box.
"""
import json
import os
import random
import shutil

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "templates")
rng = random.Random(2026)

FONTS = {m["family"]: m["category"] for m in json.load(open(os.path.join(ROOT, "assets", "fonts", "manifest.json"), encoding="utf-8"))}
DECOS = {d["id"]: d for d in json.load(open(os.path.join(ROOT, "assets", "decorations", "index.json")))}
TEXTURES = [t["id"] for t in json.load(open(os.path.join(ROOT, "assets", "textures", "index.json"), encoding="utf-8"))]
PHRASES = json.load(open(os.path.join(ROOT, "tools", "phrases.json"), encoding="utf-8"))


def pick(names):
    out = [n for n in names if n in FONTS]
    assert out, names
    return out


SCRIPT = pick(["Great Vibes", "Allura", "Alex Brush", "Pinyon Script", "Parisienne", "Imperial Script", "Corinthia", "Ephesis",
               "Ms Madi", "Love Light", "Fleur De Leah", "WindSong", "Birthstone", "Dancing Script", "Moon Dance", "Petemoss"])
SERIF = pick(["Playfair Display", "Cormorant Garamond", "Cormorant", "EB Garamond", "Prata", "Bodoni Moda", "Libre Caslon Display",
              "Lora", "Noto Serif Display", "Fraunces", "Spectral", "Cormorant Infant"])
SANS = pick(["Montserrat", "Be Vietnam Pro", "Josefin Sans", "Raleway", "Quicksand", "Jost", "Tenor Sans", "Urbanist", "Lexend"])

INK, GOLD, CHAMPAGNE, ROSE, SAGE, NAVY, BURGUNDY, TAUPE, WHITE = (
    "#FF3A2E2A", "#FFB08D57", "#FFC9A96E", "#FFB5838D", "#FF7D8F69", "#FF2F3E56", "#FF7A2E3A", "#FF8C7B6B", "#FFFFFFFF")
TEXT_COLORS = [INK, GOLD, ROSE, SAGE, NAVY, BURGUNDY, TAUPE]

counts = {}


def emit(t):
    t.setdefault("tags", [])
    t.setdefault("spread", False)
    t.setdefault("background", {"kind": "color", "color": WHITE})
    t.setdefault("slots", [])
    t.setdefault("texts", [])
    t.setdefault("decorations", [])
    t["imageCount"] = len(t["slots"])
    for s in t["slots"]:
        s["rect"] = [round(v, 5) for v in s["rect"]]
    for x in t["texts"] + t["decorations"]:
        x["rect"] = [round(v, 5) for v in x["rect"]]
    kind = t["kind"]
    os.makedirs(os.path.join(OUT, kind), exist_ok=True)
    with open(os.path.join(OUT, kind, t["id"] + ".json"), "w", encoding="utf-8") as f:
        json.dump(t, f, ensure_ascii=False, indent=1)
    counts[kind] = counts.get(kind, 0) + 1


def txt(rect, text, family, size, color=INK, **kw):
    style = {"family": family, "sizeRel": size, "color": color, "align": kw.pop("align", "center"), "fitToBox": True}
    style.update(kw)
    return {"rect": rect, "text": text, "style": style}


def deco(svg, rect, tint=GOLD, rotation=0):
    assert svg in DECOS, svg
    return {"svg": svg, "rect": rect, "tint": tint, "rotation": rotation}


def deco_rect_centered(svg, cx, cy, w, page_aspect=1.0):
    """Rect for an ornament of width w (normalized), keeping its own aspect on a page of given aspect."""
    a = DECOS[svg]["aspect"]
    h = w * page_aspect / a
    return [cx - w / 2, cy - h / 2, w, h]


# --------------------------------------------------------------------------- text decor (≥120)
def text_templates():
    en, vi = PHRASES["en"], PHRASES["vi"]
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"text-{n:03d}"

    # R1 script title alone
    for i, p in enumerate(en[:16]):
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 3.4, "tags": ["chữ viết tay"],
              "texts": [txt([0, 0.05, 1, 0.9], p, SCRIPT[i % len(SCRIPT)], 0.62, TEXT_COLORS[i % 4])]})
    # R2 script title + spaced uppercase date
    for i, p in enumerate(en[16:32]):
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 2.6, "tags": ["chữ viết tay", "ngày cưới"],
              "texts": [txt([0, 0, 1, 0.68], p, SCRIPT[(i + 3) % len(SCRIPT)], 0.5, TEXT_COLORS[(i + 1) % 5]),
                        txt([0, 0.72, 1, 0.22], "{{date}}", SANS[i % len(SANS)], 0.11, TAUPE, uppercase=True, letterSpacingPct=40)]})
    # R3 uppercase serif between dividers
    dividers = ["divider-01", "divider-02", "divider-03", "divider-05", "divider-06", "divider-12"]
    for i, p in enumerate(vi[:14]):
        d = dividers[i % len(dividers)]
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 3.2, "tags": ["tiếng Việt"],
              "decorations": [deco(d, [0.2, 0.02, 0.6, 0.12], GOLD), deco(d, [0.2, 0.86, 0.6, 0.12], GOLD)],
              "texts": [txt([0, 0.18, 1, 0.64], p, SERIF[i % len(SERIF)], 0.3, INK, uppercase=True, letterSpacingPct=22)]})
    # R4 monogram
    monos = ["monogram-01", "monogram-02", "monogram-03", "monogram-04", "monogram-05", "monogram-07"]
    for i in range(12):
        m = monos[i % len(monos)]
        fam = SCRIPT[i % len(SCRIPT)] if i % 2 == 0 else SERIF[i % len(SERIF)]
        emit({"id": tid(), "kind": "text", "name": "Chữ lồng", "aspect": 1.0, "tags": ["monogram"],
              "decorations": [deco(m, [0.04, 0.04, 0.92, 0.92], [GOLD, SAGE, ROSE][i % 3])],
              "texts": [txt([0.15, 0.3, 0.7, 0.4], "{{brideInitial}} & {{groomInitial}}", fam, 0.2 if i % 2 else 0.24, INK),
                        txt([0.2, 0.68, 0.6, 0.1], "{{date}}", SANS[i % len(SANS)], 0.045, TAUPE, letterSpacingPct=30)]})
    # R5 stacked names
    for i in range(14):
        sc = SCRIPT[(i * 2) % len(SCRIPT)]
        emit({"id": tid(), "kind": "text", "name": "Tên cô dâu chú rể", "aspect": 1.5, "tags": ["tên"],
              "texts": [txt([0, 0.02, 1, 0.38], "{{bride}}", sc, 0.27, TEXT_COLORS[i % 5]),
                        txt([0, 0.38, 1, 0.2], "&", SERIF[i % len(SERIF)], 0.13, GOLD),
                        txt([0, 0.56, 1, 0.38], "{{groom}}", sc, 0.27, TEXT_COLORS[i % 5])]})
    # R6 date-centric
    for i, p in enumerate(["Save the Date", "Our Wedding", "Wedding Day", "The Big Day", "Ngày chung đôi", "Lễ thành hôn",
                           "Hôn lễ", "Ngày hạnh phúc", "Our Day", "Mùa cưới", "Hello Forever", "Tân hôn"]):
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 2.2, "tags": ["ngày cưới"],
              "texts": [txt([0, 0.02, 1, 0.22], p, SANS[i % len(SANS)], 0.1, TAUPE, uppercase=True, letterSpacingPct=45),
                        txt([0, 0.25, 1, 0.5], "{{date}}", SERIF[i % len(SERIF)], 0.33, INK),
                        txt([0, 0.76, 1, 0.22], "{{venue}}", SCRIPT[i % len(SCRIPT)], 0.14, GOLD)]})
    # R7 Vietnamese serif + English script accent layered
    for i in range(14):
        v, e = vi[(14 + i) % len(vi)], en[(i * 3) % len(en)]
        emit({"id": tid(), "kind": "text", "name": v, "aspect": 2.6, "tags": ["tiếng Việt", "chữ viết tay"],
              "texts": [txt([0, 0.1, 1, 0.45], v, SERIF[(i + 2) % len(SERIF)], 0.2, TAUPE, uppercase=True, letterSpacingPct=18),
                        txt([0.05, 0.42, 0.9, 0.5], e, SCRIPT[(i + 5) % len(SCRIPT)], 0.32, GOLD)]})
    # R8 vertical column
    for i, p in enumerate(["Love Story", "Forever", "Together", "Just Married", "Mãi bên nhau", "Chung đôi", "Đẹp đôi", "Our Day",
                           "Viên mãn", "Pure Love"]):
        words = p.split(" ")
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 0.55, "tags": ["dọc"],
              "texts": [txt([0, 0.05, 1, 0.9], "\n".join(words), SANS[i % len(SANS)] if i % 2 else SERIF[i % len(SERIF)],
                            0.12, INK, uppercase=True, letterSpacingPct=30, lineHeight=1.5)]})
    # R9 arch / frame with phrase inside
    for i, p in enumerate(vi[28:40]):
        frame = ["monogram-06", "frame-04", "frame-06", "monogram-01"][i % 4]
        a = DECOS[frame]["aspect"]
        emit({"id": tid(), "kind": "text", "name": p, "aspect": a, "tags": ["khung"],
              "decorations": [deco(frame, [0.02, 0.02, 0.96, 0.96], [GOLD, ROSE, SAGE][i % 3])],
              "texts": [txt([0.12, 0.32, 0.76, 0.3], p, SCRIPT[(i + 1) % len(SCRIPT)], 0.11, INK),
                        txt([0.15, 0.62, 0.7, 0.1], "{{bride}} & {{groom}}", SANS[i % len(SANS)], 0.035, TAUPE, uppercase=True, letterSpacingPct=25)]})
    # R10 sparkle accent caption
    for i, p in enumerate(en[32:42]):
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 3.0, "tags": ["lấp lánh"],
              "decorations": [deco("sparkle-02", [0.0, 0.1, 0.14, 0.42], GOLD), deco("sparkle-01", [0.88, 0.55, 0.1, 0.3], GOLD)],
              "texts": [txt([0.1, 0.05, 0.8, 0.9], p, SCRIPT[(i + 7) % len(SCRIPT)], 0.5, INK)]})
    # R11 floral underline
    for i, p in enumerate(vi[:12]):
        fl = ["floral-07", "floral-02", "floral-01", "floral-03"][i % 4]
        emit({"id": tid(), "kind": "text", "name": p, "aspect": 2.8, "tags": ["hoa lá", "tiếng Việt"],
              "decorations": [deco(fl, [0.18, 0.66, 0.64, 0.26], [SAGE, GOLD, ROSE][i % 3])],
              "texts": [txt([0, 0.02, 1, 0.64], p, SCRIPT[(i + 4) % len(SCRIPT)], 0.36, INK)]})
    # R12 names with heart divider
    for i in range(10):
        emit({"id": tid(), "kind": "text", "name": "Tên + trái tim", "aspect": 2.4, "tags": ["tên"],
              "decorations": [deco("divider-04", [0.15, 0.44, 0.7, 0.12], ROSE if i % 2 else GOLD)],
              "texts": [txt([0, 0.02, 1, 0.42], "{{bride}}", SERIF[i % len(SERIF)], 0.22, INK, uppercase=True, letterSpacingPct=20),
                        txt([0, 0.56, 1, 0.42], "{{groom}}", SERIF[i % len(SERIF)], 0.22, INK, uppercase=True, letterSpacingPct=20)]})


# --------------------------------------------------------------------------- geometry helpers
def grid(rows, cols, aspect, margin, gutter, box=(0, 0, 1, 1)):
    """Equal grid inside box (normalized); margin/gutter are fractions of the page's short side."""
    bx, by, bw, bh = box
    short = min(aspect, 1.0)
    mx, my = margin * short / aspect, margin * short
    gx, gy = gutter * short / aspect, gutter * short
    w = (bw - 2 * mx - (cols - 1) * gx) / cols
    h = (bh - 2 * my - (rows - 1) * gy) / rows
    return [[bx + mx + c * (w + gx), by + my + r * (h + gy), w, h] for r in range(rows) for c in range(cols)]


def split(rect, n, aspect, gutter, depth=0):
    """Recursive guillotine split of rect into n cells, choosing the cut along the longer side."""
    if n == 1:
        return [rect]
    x, y, w, h = rect
    ratios = [1 / 2, 1 / 3, 2 / 5, 3 / 5, 2 / 3]
    r = rng.choice(ratios)
    n1 = max(1, min(n - 1, round(n * r)))
    short = min(aspect, 1.0)
    if w * aspect >= h:  # cut vertically
        g = gutter * short / aspect
        w1 = (w - g) * r
        return split([x, y, w1, h], n1, aspect, gutter, depth + 1) + split([x + w1 + g, y, w - w1 - g, h], n - n1, aspect, gutter, depth + 1)
    g = gutter * short
    h1 = (h - g) * r
    return split([x, y, w, h1], n1, aspect, gutter, depth + 1) + split([x, y + h1 + g, w, h - h1 - g], n - n1, aspect, gutter, depth + 1)


def orient(rect, aspect):
    a = rect[2] * aspect / rect[3]
    return "portrait" if a < 0.9 else "landscape" if a > 1.1 else "any"


def slots(rects, aspect, radius=0.0, **kw):
    return [dict({"rect": r, "orientation": orient(r, aspect), "cornerRadius": radius}, **kw) for r in rects]


def inset(box, aspect, margin):
    short = min(aspect, 1.0)
    mx, my = margin * short / aspect, margin * short
    return [box[0] + mx, box[1] + my, box[2] - 2 * mx, box[3] - 2 * my]


# --------------------------------------------------------------------------- collage / BTS (≥100)
def collage_templates():
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"collage-{n:03d}"

    aspects = [1.0, 0.8, 1.25, 0.707, 1.414]
    grids = {2: [(1, 2), (2, 1)], 3: [(1, 3), (3, 1)], 4: [(2, 2)], 6: [(2, 3), (3, 2)], 9: [(3, 3)]}
    for count, shapes in grids.items():
        for rows, cols in shapes:
            for ai, a in enumerate(aspects[:3]):
                g = [0.0, 0.02, 0.035][ai]
                m = [0.0, 0.04, 0.06][ai]
                emit({"id": tid(), "kind": "collage", "name": f"Lưới {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "lưới"],
                      "slots": slots(grid(rows, cols, a, m, g), a, 0.0 if g == 0 else 0.02)})
    # hero + small stack
    for k in (2, 3, 4):
        for side in ("left", "right", "top", "bottom"):
            for a in (1.0, 1.25, 0.8):
                gut = 0.02
                body = inset([0, 0, 1, 1], a, 0.04)
                short = min(a, 1.0)
                if side in ("left", "right"):
                    gx = gut * short / a
                    hw = body[2] * 0.62
                    hero = [body[0], body[1], hw, body[3]] if side == "left" else [body[0] + body[2] - hw, body[1], hw, body[3]]
                    sx = body[0] + hw + gx if side == "left" else body[0]
                    col = [sx, body[1], body[2] - hw - gx, body[3]]
                    smalls = grid(k, 1, a, 0, gut, col)
                else:
                    gy = gut * short
                    hh = body[3] * 0.62
                    hero = [body[0], body[1], body[2], hh] if side == "top" else [body[0], body[1] + body[3] - hh, body[2], hh]
                    sy = body[1] + hh + gy if side == "top" else body[1]
                    row = [body[0], sy, body[2], body[3] - hh - gy]
                    smalls = grid(1, k, a, 0, gut, row)
                emit({"id": tid(), "kind": "collage", "name": f"Ảnh lớn + {k} ảnh nhỏ", "aspect": a, "tags": [f"{k + 1} ảnh", "ảnh lớn"],
                      "slots": slots([hero] + smalls, a)})
    # mosaics
    for count in (3, 4, 5, 6, 7):
        for v in range(4):
            a = aspects[(count + v) % len(aspects)]
            emit({"id": tid(), "kind": "collage", "name": f"Ghép tự do {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "mosaic"],
                  "slots": slots(split(inset([0, 0, 1, 1], a, 0.03), count, a, 0.018), a)})
    # film strip
    for count in (3, 4, 5):
        for a in (1.414, 0.707):
            horizontal = a > 1
            body = inset([0, 0, 1, 1], a, 0.08)
            cells = grid(1, count, a, 0, 0.025, body) if horizontal else grid(count, 1, a, 0, 0.025, body)
            emit({"id": tid(), "kind": "collage", "name": f"Dải phim {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "phim", "behind the scenes"],
                  "background": {"kind": "color", "color": "#FF1F1C1A"}, "slots": slots(cells, a)})
    # polaroid
    for count in (1, 2, 3, 4):
        for v in range(2):
            a = [1.0, 1.25][v]
            centers = {1: [(0.5, 0.47)], 2: [(0.3, 0.45), (0.7, 0.52)], 3: [(0.22, 0.42), (0.5, 0.56), (0.78, 0.42)],
                       4: [(0.28, 0.3), (0.72, 0.32), (0.3, 0.72), (0.7, 0.7)]}[count]
            size = {1: 0.62, 2: 0.42, 3: 0.32, 4: 0.36}[count]
            fr = []
            for i, (cx, cy) in enumerate(centers):
                h = size
                w = h * 0.86 / a
                fr.append({"rect": [cx - w / 2, cy - h / 2, w, h], "orientation": "portrait", "rotation": rng.choice([-4, -3, -2, 2, 3, 4]),
                           "border": 0.06, "borderColor": WHITE})
            texts = [txt([0.1, 0.88, 0.8, 0.1], "{{bride}} & {{groom}}", SCRIPT[count % len(SCRIPT)], 0.055, INK)] if count < 4 else []
            emit({"id": tid(), "kind": "collage", "name": f"Polaroid {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "polaroid", "behind the scenes"],
                  "background": {"kind": "texture", "textureId": TEXTURES[(count + v) % len(TEXTURES)]}, "slots": fr, "texts": texts})
    # magazine with text block
    for i in range(8):
        a = [0.707, 0.8, 1.0, 1.25][i % 4]
        body = inset([0, 0, 1, 1], a, 0.05)
        hero = [body[0], body[1], body[2], body[3] * 0.64]
        count = 2 + i % 2
        row = [body[0] + body[2] * 0.45, body[1] + body[3] * 0.68, body[2] * 0.55, body[3] * 0.32]
        smalls = grid(1, count - 1, a, 0, 0.02, row)
        emit({"id": tid(), "kind": "collage", "name": "Tạp chí", "aspect": a, "tags": [f"{count} ảnh", "tạp chí"],
              "slots": slots([hero] + smalls, a),
              "texts": [txt([body[0], body[1] + body[3] * 0.69, body[2] * 0.42, body[3] * 0.14], PHRASES["en"][i * 3], SCRIPT[i % len(SCRIPT)], 0.06, INK, align="left"),
                        txt([body[0], body[1] + body[3] * 0.84, body[2] * 0.42, body[3] * 0.1], "{{bride}} & {{groom}}", SANS[i % len(SANS)], 0.024, TAUPE,
                            align="left", uppercase=True, letterSpacingPct=25)]})
    # single photo with mat
    for i, a in enumerate(aspects):
        emit({"id": tid(), "kind": "collage", "name": "Một ảnh có viền", "aspect": a, "tags": ["1 ảnh"],
              "background": {"kind": "texture", "textureId": TEXTURES[i % len(TEXTURES)]},
              "slots": slots([inset([0, 0, 1, 1], a, 0.08)], a)})


# --------------------------------------------------------------------------- social (≥60)
def social_templates():
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"social-{n:03d}"

    aspects = {"1:1": 1.0, "4:5": 0.8, "9:16": 0.5625}
    for label, a in aspects.items():
        for count in (1, 2, 3, 4):
            # bottom band
            band_h = 0.18 if a < 0.7 else 0.22
            area = [0, 0, 1, 1 - band_h]
            cells = [area] if count == 1 else split(area, count, a, 0.012)
            emit({"id": tid(), "kind": "social", "name": f"{label} — dải chữ dưới", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "slots": slots(cells, a),
                  "texts": [txt([0.05, 1 - band_h + 0.02, 0.9, band_h * 0.55], "{{bride}} & {{groom}}", SCRIPT[count % len(SCRIPT)], band_h * 0.32, INK),
                            txt([0.05, 1 - band_h * 0.38, 0.9, band_h * 0.3], "{{date}}", SANS[count % len(SANS)], band_h * 0.12, TAUPE,
                                uppercase=True, letterSpacingPct=35)]})
            # names over photo
            cells = [[0, 0, 1, 1]] if count == 1 else split([0, 0, 1, 1], count, a, 0.008)
            emit({"id": tid(), "kind": "social", "name": f"{label} — chữ trên ảnh", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "slots": slots(cells, a),
                  "texts": [txt([0.06, 0.4, 0.88, 0.2], PHRASES["en"][count + 4], SCRIPT[(count + 2) % len(SCRIPT)], 0.09 if a > 0.7 else 0.06, WHITE,
                                shadow=True, shadowColor="#80000000", shadowBlur=1.5)]})
            # side panel / top panel
            if a >= 0.8:
                panel = [0, 0, 0.36, 1]
                area = [0.36, 0, 0.64, 1]
                tr = [0.03, 0.3, 0.3, 0.4]
            else:
                panel = [0, 0, 1, 0.26]
                area = [0, 0.26, 1, 0.74]
                tr = [0.06, 0.04, 0.88, 0.18]
            cells = [area] if count == 1 else split(area, count, a, 0.01)
            color = ["#FFF4EDE4", "#FFEDE6EA", "#FFE8EDE4", "#FFF7F3EE"][count - 1]
            emit({"id": tid(), "kind": "social", "name": f"{label} — khung chữ bên", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "background": {"kind": "color", "color": color},
                  "slots": slots(cells, a),
                  "texts": [txt(tr, PHRASES["vi"][count * 3] + "\n{{bride}} & {{groom}}", SERIF[count % len(SERIF)], 0.035 if a < 0.7 else 0.045, INK,
                                lineHeight=1.5)]})
            # framed on texture
            body = inset([0, 0, 1, 0.82], a, 0.07)
            cells = [body] if count == 1 else split(body, count, a, 0.015)
            emit({"id": tid(), "kind": "social", "name": f"{label} — nền giấy", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "background": {"kind": "texture", "textureId": TEXTURES[count % len(TEXTURES)]},
                  "slots": slots(cells, a),
                  "decorations": [deco("divider-03", [0.3, 0.84, 0.4, 0.04 * a], GOLD)],
                  "texts": [txt([0.05, 0.86, 0.9, 0.12], PHRASES["en"][count * 5 % len(PHRASES["en"])], SCRIPT[(count + 5) % len(SCRIPT)], 0.06 if a > 0.7 else 0.045, INK)]})
    # story extras (9:16): text-only announcements and 5-photo
    for i in range(12):
        a = 0.5625
        cells = split([0.06, 0.18, 0.88, 0.62], 2 + i % 4, a, 0.012)
        emit({"id": tid(), "kind": "social", "name": "Story — thông báo", "aspect": a, "tags": ["9:16", f"{len(cells)} ảnh"],
              "background": {"kind": "texture", "textureId": TEXTURES[i % len(TEXTURES)]},
              "slots": slots(cells, a, 0.03),
              "texts": [txt([0.06, 0.04, 0.88, 0.1], ["Save the Date", "Just Married", "Our Wedding", "Ngày chung đôi"][i % 4], SCRIPT[i % len(SCRIPT)], 0.05, INK),
                        txt([0.06, 0.83, 0.88, 0.06], "{{bride}} & {{groom}}", SERIF[i % len(SERIF)], 0.025, INK, uppercase=True, letterSpacingPct=20),
                        txt([0.06, 0.9, 0.88, 0.05], "{{date}} · {{venue}}", SANS[i % len(SANS)], 0.015, TAUPE, letterSpacingPct=20)]})


# --------------------------------------------------------------------------- album (≥80)
ALBUM_PAGES = {"25x30-p": (250, 300), "25x30-l": (300, 250), "30x40-p": (300, 400), "30x40-l": (400, 300)}


def album_templates():
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"album-{n:03d}"

    for key, (pw, ph) in ALBUM_PAGES.items():
        sa = 2 * pw / ph  # spread aspect
        pa = pw / ph
        mm = lambda v: v / (2 * pw)  # mm -> normalized spread width
        mmy = lambda v: v / ph
        safe_x, safe_y = mm(15), mmy(15)
        fold = mm(25)  # keep text at least 25 mm from the album fold
        text_w = 0.5 - safe_x - fold
        gut = 0.012
        L = [0, 0, 0.5, 1]
        R = [0.5, 0, 0.5, 1]

        def page_inset(box, m=15):
            return [box[0] + mm(m), box[1] + mmy(m), box[2] - 2 * mm(m), box[3] - 2 * mmy(m)]

        def spread(name, frames, texts=(), tags=(), bg=None, decos=()):
            emit({"id": tid(), "kind": "album", "name": f"{name} ({key.replace('-p', ' dọc').replace('-l', ' ngang')})",
                  "aspect": round(sa, 4), "spread": True, "tags": [key] + list(tags),
                  "background": bg or {"kind": "color", "color": WHITE},
                  "slots": slots(frames, sa), "texts": list(texts), "decorations": list(decos)})

        def single(name, frames, texts=(), tags=(), bg=None, decos=()):
            emit({"id": tid(), "kind": "album", "name": f"{name} ({key.replace('-p', ' dọc').replace('-l', ' ngang')})",
                  "aspect": round(pa, 4), "spread": False, "tags": [key] + list(tags),
                  "background": bg or {"kind": "color", "color": WHITE},
                  "slots": slots(frames, pa), "texts": list(texts), "decorations": list(decos)})

        # 1. full-bleed panorama
        spread("Toàn cảnh tràn trang", [[0, 0, 1, 1]], tags=["panorama", "1 ảnh"])
        # 2. intro: text left, hero right
        spread("Trang mở đầu", [[0.5, 0, 0.5, 1]], tags=["intro", "1 ảnh"],
               bg={"kind": "texture", "textureId": "paper-02"},
               texts=[txt([safe_x, 0.22, text_w, 0.32], "{{bride}}\n&\n{{groom}}", SCRIPT[0], 0.1, INK, lineHeight=1.1),
                      txt([safe_x, 0.6, text_w, 0.06], "{{date}}", SANS[0], 0.022, TAUPE, uppercase=True, letterSpacingPct=40),
                      txt([safe_x, 0.67, text_w, 0.05], "{{venue}}", SERIF[1], 0.022, TAUPE)],
               decos=[deco("divider-07", [0.13, 0.55, 0.24, 0.04], GOLD)])
        # 3. hero left + 2/3 stacked right
        for k in (2, 3):
            right = grid(k, 1, sa, 0, gut, page_inset(R))
            spread(f"Ảnh lớn + {k} ảnh", [L] + right, tags=[f"{k + 1} ảnh"])
        # 4. 2 + 2
        spread("Hai trang đối xứng 4 ảnh", grid(2, 1, sa, 0, gut, page_inset(L)) + grid(2, 1, sa, 0, gut, page_inset(R)), tags=["4 ảnh"])
        # 5. 3 + 3 grid
        spread("Lưới 6 ảnh", grid(3, 1, sa, 0, gut, page_inset(L, 20)) + grid(3, 1, sa, 0, gut, page_inset(R, 20)), tags=["6 ảnh"])
        # 6. center band panorama + small photos
        band = [0, 0.06, 1, 0.56]
        smalls = grid(1, 2, sa, 0, gut, [mm(20), 0.66, 0.5 - mm(40), 0.27]) + grid(1, 2, sa, 0, gut, [0.5 + mm(20), 0.66, 0.5 - mm(40), 0.27])
        spread("Dải toàn cảnh giữa", [band] + smalls, tags=["5 ảnh"])
        # 7. closing page: photo left, text right
        spread("Trang kết", [page_inset(L, 25)], tags=["kết", "1 ảnh"],
               bg={"kind": "texture", "textureId": "linen-01"},
               texts=[txt([0.5 + fold, 0.38, text_w, 0.14], "Thank You", SCRIPT[2], 0.12, INK),
                      txt([0.5 + fold, 0.54, text_w, 0.06], "{{bride}} & {{groom}}", SERIF[0], 0.026, TAUPE, uppercase=True, letterSpacingPct=25)])
        # 8. mosaic spreads
        for count in (3, 4, 5):
            left = split(page_inset(L), (count + 1) // 2, sa, gut)
            right = split(page_inset(R), count // 2 + (1 if count == 3 else 0) if count == 3 else count // 2, sa, gut)
            spread(f"Ghép tự do {len(left) + len(right)} ảnh", left + right, tags=[f"{len(left) + len(right)} ảnh"])
        # 9. half bleed + text
        spread("Nửa tràn + chữ", [L, page_inset([0.5, 0, 0.5, 0.7], 20)], tags=["2 ảnh"],
               texts=[txt([0.5 + fold, 0.74, text_w, 0.1], PHRASES["vi"][1], SCRIPT[3], 0.05, INK)])
        # 9b. hero right + stack left (mirror)
        for k in (2, 3):
            left = grid(k, 1, sa, 0, gut, page_inset(L))
            spread(f"{k} ảnh + ảnh lớn", left + [R], tags=[f"{k + 1} ảnh"])
        # 9c. staggered three
        spread("Ba ảnh so le", [page_inset([0, 0, 0.5, 0.62], 18), page_inset([0.5, 0.0, 0.25, 0.55], 12),
                                page_inset([0.5, 0.45, 0.5, 0.55], 18)], tags=["3 ảnh"], bg={"kind": "texture", "textureId": "paper-01"})
        # 10. two-page portraits
        spread("Hai ảnh dọc", [page_inset(L, 30), page_inset(R, 30)], tags=["2 ảnh"], bg={"kind": "texture", "textureId": "paper-01"})
        # single pages
        single("Một ảnh tràn trang", [[0, 0, 1, 1]], tags=["1 ảnh"])
        single("Một ảnh có lề", [inset([0, 0, 1, 1], pa, 0.08)], tags=["1 ảnh"], bg={"kind": "texture", "textureId": "paper-02"})
        single("Hai ảnh", grid(2, 1, pa, 0.06, 0.02) if pa < 1 else grid(1, 2, pa, 0.06, 0.02), tags=["2 ảnh"])
        single("Bốn ảnh", grid(2, 2, pa, 0.06, 0.02), tags=["4 ảnh"])
        single("Trang chữ", [], tags=["chữ", "intro"], bg={"kind": "texture", "textureId": "paper-02"},
               texts=[txt([0.1, 0.35, 0.8, 0.18], "{{bride}} & {{groom}}", SCRIPT[1], 0.07, INK),
                      txt([0.1, 0.55, 0.8, 0.06], "{{date}}", SANS[2], 0.022, TAUPE, uppercase=True, letterSpacingPct=40)],
               decos=[deco("floral-07", [0.25, 0.27, 0.5, 0.06], SAGE)])
        single("Ảnh + chữ", [inset([0, 0, 1, 0.75], pa, 0.07)], tags=["1 ảnh"],
               texts=[txt([0.1, 0.78, 0.8, 0.12], PHRASES["en"][5], SCRIPT[4], 0.05, INK)])


def main():
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    text_templates()
    collage_templates()
    social_templates()
    album_templates()
    print(counts, sum(counts.values()))


main()
