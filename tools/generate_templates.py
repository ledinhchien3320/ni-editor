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


SCRIPT = pick(["Allura", "Ephesis", "WindSong", "Corinthia", "Great Vibes", "Pinyon Script"])
SERIF = pick(["Cormorant Garamond", "Cormorant", "EB Garamond", "Libre Bodoni", "Playfair Display", "Libre Caslon Display",
              "Noto Serif Display", "Spectral", "Cormorant Upright", "Lora"])
SANS = pick(["Montserrat", "Jost", "Tenor Sans", "Josefin Sans", "Questrial", "Raleway", "Urbanist", "Be Vietnam Pro"])
CONDENSED = pick(["Oswald", "Big Shoulders Display", "Barlow Condensed"])
STAMP = pick(["Chakra Petch"])
KR = pick(["Gowun Batang", "Nanum Myeongjo", "Noto Serif KR", "Gowun Dodum"])
ZH = pick(["Noto Serif SC", "ZCOOL XiaoWei"])
ZH_BRUSH = pick(["Ma Shan Zheng"])

# Minimal, Korean/Chinese editorial palette: black, greys, white over photos, one film-stamp orange.
INK, CHARCOAL, GREY, LIGHT, WHITE, STAMP_ORANGE = "#FF1E1E1E", "#FF3C3C3C", "#FF8A8A8A", "#FFC8C8C8", "#FFFFFFFF", "#FFE07A2F"
GOLD = CHAMPAGNE = ROSE = SAGE = NAVY = BURGUNDY = TAUPE = GREY  # legacy names used by layout recipes
TEXT_COLORS = [INK, CHARCOAL, GREY]
WHITE_BG = {"kind": "color", "color": WHITE}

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


BRAND_LINES = [
    "{{studio}}  ·  {{set}}",
    "Photographed by {{studio}}",
    "{{studio}}",
    "© {{studio}}",
    "Shot at {{set}}",
    "{{set}}  /  {{studio}}",
    "{{studio}} — {{set}}",
    "A {{studio}} story",
]


SHORT_BRAND = ["{{studio}}", "© {{studio}}", "Shot at {{set}}", "{{set}}"]


def brand(rect, size, i=0, color=None, align="center", line=None):
    """Small studio signature: spaced uppercase sans, light grey by default. Edit {{studio}}/{{set}} once in the app."""
    return txt(rect, line or BRAND_LINES[i % len(BRAND_LINES)], SANS[i % len(SANS)], size, color or GREY, align=align,
               uppercase=True, letterSpacingPct=45)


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
    en, zh, ko = PHRASES["en"], PHRASES["zh"], PHRASES["ko"]
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"text-{n:03d}"

    def emit_text(name, aspect, texts, decorations=(), tags=()):
        emit({"id": tid(), "kind": "text", "name": name, "aspect": aspect, "tags": list(tags), "texts": texts, "decorations": list(decorations)})

    names = "{{bride}} & {{groom}}"
    # R1 magazine stack: tiny spaced label, names, tiny date
    for i in range(14):
        align = ["center", "left"][i % 2]
        x = 0.0
        emit_text("The wedding of", 2.6, [
            txt([x, 0.0, 1, 0.16], "THE WEDDING OF", SANS[i % len(SANS)], 0.09, GREY, align=align, letterSpacingPct=60),
            txt([x, 0.2, 1, 0.5], "{{bride}} &\n{{groom}}" if i % 3 == 0 else names, SERIF[i % len(SERIF)], 0.32, INK, align=align,
                uppercase=i % 3 == 0, letterSpacingPct=8 if i % 3 == 0 else 0, lineHeight=1.05),
            txt([x, 0.78, 1, 0.16], "{{date}}", SANS[(i + 3) % len(SANS)], 0.09, GREY, align=align, letterSpacingPct=45)], tags=["tạp chí"])
    # R2 lowercase serif phrase + hairline + date
    for i, p in enumerate(en[:14]):
        emit_text(p, 3.0, [
            txt([0, 0.0, 1, 0.55], p.lower(), SERIF[(i + 2) % len(SERIF)], 0.42, INK),
            txt([0, 0.72, 1, 0.2], "{{date}}", SANS[i % len(SANS)], 0.1, GREY, letterSpacingPct=50)],
            [deco("line-03", [0.42, 0.6, 0.16, 0.05], LIGHT)], ["tối giản"])
    # R3 condensed magazine title + small caption
    for i, p in enumerate(["FOREVER", "ALWAYS", "WEDDING", "TOGETHER", "LOVERS", "SOULMATE", "PROMISE", "ENDLESS", "DAY ONE", "OUR DAY", "I DO", "STILL US"]):
        emit_text(p.title(), 2.4, [
            txt([0, 0.0, 1, 0.72], p, CONDENSED[i % len(CONDENSED)], 0.68, INK if i % 2 == 0 else CHARCOAL, letterSpacingPct=4),
            txt([0, 0.78, 1, 0.18], names, SANS[i % len(SANS)], 0.1, GREY, uppercase=True, letterSpacingPct=40)], tags=["tạp chí", "chữ lớn"])
    # R4 film date stamp
    for i in range(8):
        texts = [txt([0, 0.1, 1, 0.8], "{{date}}", STAMP[0], 0.55, STAMP_ORANGE, letterSpacingPct=10, align=["right", "left"][i % 2])]
        if i % 2 == 1:
            texts = [txt([0, 0.0, 1, 0.6], "{{date}}", STAMP[0], 0.5, STAMP_ORANGE, letterSpacingPct=10),
                     txt([0, 0.66, 1, 0.3], ["FILM 400", "KODAK 200", "PORTRA", "35MM"][i // 2], STAMP[0], 0.2, STAMP_ORANGE, letterSpacingPct=30)]
        emit_text("Tem ngày kiểu phim", 3.2, texts, tags=["phim"])
    # R5 Korean accent + English
    for i, (k, e) in enumerate(ko):
        emit_text(k, 2.6, [
            txt([0, 0.0, 1, 0.5], k, KR[i % len(KR)], 0.36, INK),
            txt([0, 0.56, 1, 0.18], e.upper(), SANS[i % len(SANS)], 0.09, GREY, letterSpacingPct=45),
            txt([0, 0.78, 1, 0.18], names, SERIF[i % len(SERIF)], 0.11, CHARCOAL)], tags=["Hàn"])
    # R6 Chinese accent + English
    for i, (c, e) in enumerate(zh):
        emit_text(c, 2.8, [
            txt([0, 0.0, 1, 0.48], c, ZH[i % len(ZH)], 0.34, INK, letterSpacingPct=12),
            txt([0, 0.56, 1, 0.16], e, SERIF[(i + 1) % len(SERIF)], 0.1, GREY),
            txt([0, 0.78, 1, 0.16], "{{date}}", SANS[i % len(SANS)], 0.08, GREY, letterSpacingPct=50)], tags=["Trung"])
    # R7 vertical Chinese with rotated English caption
    for i, (c, e) in enumerate([z for z in zh if len(z[0].replace(" ", "")) <= 6][:8]):
        chars = "\n".join(ch for ch in c if ch != " ")
        emit_text(c + " (dọc)", 0.5, [
            txt([0.2, 0.0, 0.6, 0.84], chars, ZH[i % len(ZH)], 0.1, INK, lineHeight=1.25),
            txt([0.0, 0.9, 1.0, 0.08], names, SANS[i % len(SANS)], 0.03, GREY, uppercase=True, letterSpacingPct=30)],
            [deco("line-03", [0.35, 0.86, 0.3, 0.02], LIGHT)], ["Trung", "dọc"])
    # R8 囍 double happiness
    for i in range(6):
        emit_text("囍", 1.2, [
            txt([0, 0.0, 1, 0.66], "囍", ZH[0], 0.6, INK if i % 2 == 0 else "#FF8E1E1E"),
            txt([0, 0.68, 1, 0.12], "DOUBLE HAPPINESS", SANS[i % len(SANS)], 0.05, GREY, letterSpacingPct=60),
            txt([0, 0.82, 1, 0.14], names, SERIF[i % len(SERIF)], 0.07, CHARCOAL)], tags=["Trung"])
    # R9 two-column caption with hairline
    for i in range(10):
        left = ["Vol.01", "No.01", "Chapter 1", "Since today", "Issue 01"][i % 5]
        emit_text("Chú thích hai cột", 5.0, [
            txt([0, 0.05, 0.3, 0.6], left, SERIF[i % len(SERIF)], 0.4, INK, align="left"),
            txt([0.38, 0.05, 0.62, 0.6], "{{bride}} × {{groom}}", SANS[i % len(SANS)], 0.22, CHARCOAL, align="right", letterSpacingPct=20, uppercase=True),
            txt([0.38, 0.7, 0.62, 0.25], "{{date}}", SANS[(i + 2) % len(SANS)], 0.16, GREY, align="right", letterSpacingPct=40)],
            [deco("line-01", [0, 0.66, 1, 0.05], LIGHT)], ["tạp chí"])
    # R10 big thin ampersand
    for i in range(8):
        emit_text("Dấu &", 2.0, [
            txt([0.3, 0.0, 0.4, 1.0], "&", SERIF[i % len(SERIF)], 0.9, LIGHT if i % 2 == 0 else GREY),
            txt([0, 0.38, 0.42, 0.24], "{{bride}}", SERIF[(i + 1) % len(SERIF)], 0.16, INK, align="right", uppercase=i % 2 == 1, letterSpacingPct=10),
            txt([0.58, 0.38, 0.42, 0.24], "{{groom}}", SERIF[(i + 1) % len(SERIF)], 0.16, INK, align="left", uppercase=i % 2 == 1, letterSpacingPct=10)], tags=["tên"])
    # R11 left editorial block with vertical hairline
    for i, p in enumerate(en[14:24]):
        emit_text(p, 2.4, [
            txt([0.06, 0.0, 0.94, 0.45], p, SERIF[(i + 3) % len(SERIF)], 0.34, INK, align="left"),
            txt([0.06, 0.52, 0.94, 0.2], names, SANS[i % len(SANS)], 0.1, CHARCOAL, align="left", uppercase=True, letterSpacingPct=30),
            txt([0.06, 0.74, 0.94, 0.2], "{{venue}} · {{date}}", SANS[(i + 1) % len(SANS)], 0.08, GREY, align="left", letterSpacingPct=20)],
            [deco("line-06", [0.0, 0.04, 0.012, 0.9], INK)], ["tạp chí"])
    # R12 thin frame with spaced names
    for i in range(10):
        frame = ["frame-09", "frame-11"][i % 2]
        emit_text("Khung chữ mảnh", 3.33, [
            txt([0.06, 0.18, 0.88, 0.4], names, SERIF[i % len(SERIF)], 0.22, INK, uppercase=True, letterSpacingPct=12),
            txt([0.06, 0.6, 0.88, 0.2], "{{date}}", SANS[i % len(SANS)], 0.11, GREY, letterSpacingPct=50)],
            [deco(frame, [0, 0, 1, 1], CHARCOAL)], ["khung"])
    # R13 light signature script
    for i in range(8):
        emit_text("Chữ ký", 3.0, [
            txt([0, 0.0, 1, 0.68], names, SCRIPT[i % len(SCRIPT)], 0.5, INK if i % 2 == 0 else CHARCOAL),
            txt([0, 0.72, 1, 0.2], "{{date}}", SANS[i % len(SANS)], 0.1, GREY, letterSpacingPct=55)], tags=["chữ ký"])
    # R14 mixed: Korean title, English names, Chinese stamp
    for i in range(8):
        k = ko[i % len(ko)][0]
        c = zh[i % len(zh)][0].split(" ")[0][:4]
        emit_text(k + " · " + c, 2.2, [
            txt([0, 0.0, 0.8, 0.4], k, KR[i % len(KR)], 0.3, INK, align="left"),
            txt([0, 0.46, 0.8, 0.2], names, SERIF[i % len(SERIF)], 0.13, CHARCOAL, align="left"),
            txt([0, 0.7, 0.8, 0.16], "{{date}}", SANS[i % len(SANS)], 0.08, GREY, align="left", letterSpacingPct=45),
            txt([0.82, 0.0, 0.18, 0.9], "\n".join(c), ZH[i % len(ZH)], 0.14, "#FF8E1E1E", lineHeight=1.1)], tags=["Hàn", "Trung"])

    zq, zm, km, ep = PHRASES["zh_quotes"], PHRASES["zh_mood"], PHRASES["ko_mood"], PHRASES["en_photo"]
    # P1 one-sheet movie poster: cast line, big title, tagline, release line, billing block
    for i, title in enumerate(ep[:12]):
        cjk = (zm[i % len(zm)][0], ZH[i % len(ZH)]) if i % 2 == 0 else (km[i % len(km)][0], KR[i % len(KR)])
        emit_text(title, 0.72, [
            txt([0.06, 0.03, 0.88, 0.05], "{{bride}}      {{groom}}", SANS[i % len(SANS)], 0.022, CHARCOAL, uppercase=True, letterSpacingPct=45),
            txt([0.06, 0.3, 0.88, 0.22], title.upper() if i % 3 else title, (CONDENSED + SERIF)[i % (len(CONDENSED) + len(SERIF))], 0.1, INK, letterSpacingPct=6),
            txt([0.06, 0.53, 0.88, 0.07], cjk[0], cjk[1], 0.035, GREY, letterSpacingPct=25),
            txt([0.06, 0.76, 0.88, 0.04], ["COMING SOON", "IN THEATERS {{date}}", "NOW SHOWING", "PREMIERE {{date}}"][i % 4], SANS[(i + 1) % len(SANS)], 0.02, INK, uppercase=True, letterSpacingPct=55),
            txt([0.1, 0.83, 0.8, 0.09], "STARRING {{bride}} AND {{groom}}  ·  PHOTOGRAPHY BY LOVE  ·  "
                "MUSIC BY THE WIND  ·  DIRECTED BY FATE  ·  {{venue}}  ·  {{date}}", CONDENSED[i % len(CONDENSED)], 0.014, GREY, uppercase=True, lineHeight=1.3),
            brand([0.1, 0.93, 0.8, 0.03], 0.012, line="A {{studio}} film  ·  {{set}}")],
            tags=["poster", "phim"])
    # P2 teaser poster: title + date only
    for i, title in enumerate(ep[12:20] + ["Forever", "Us"]):
        emit_text(title + " (teaser)", 0.75, [
            txt([0.08, 0.38, 0.84, 0.16], title, SERIF[(i + 4) % len(SERIF)], 0.08, INK),
            txt([0.08, 0.86, 0.84, 0.04], "{{date}}", SANS[i % len(SANS)], 0.02, GREY, letterSpacingPct=70)],
            [deco("line-03", [0.42, 0.56, 0.16, 0.01], LIGHT)], ["poster", "teaser"])
    # P3 photo exhibition poster (Swiss grid): big number, info grid, vertical CJK title
    for i in range(10):
        zt = zm[(i + 3) % len(zm)]
        emit_text("Triển lãm ảnh", 0.72, [
            txt([0.06, 0.02, 0.6, 0.3], ["26", "01", "N°7", "35", "400"][i % 5], CONDENSED[i % len(CONDENSED)], 0.26, INK, align="left"),
            txt([0.06, 0.62, 0.55, 0.05], "PHOTOGRAPHY EXHIBITION", SANS[i % len(SANS)], 0.018, INK, align="left", letterSpacingPct=35),
            txt([0.06, 0.68, 0.55, 0.05], zt[1].upper(), SANS[(i + 2) % len(SANS)], 0.016, GREY, align="left", letterSpacingPct=25),
            txt([0.06, 0.8, 0.55, 0.14], "{{bride}} & {{groom}}\n{{venue}}\n{{date}}", SANS[(i + 4) % len(SANS)], 0.017, CHARCOAL, align="left", lineHeight=1.6),
            txt([0.78, 0.36, 0.16, 0.6], "\n".join(zt[0]), ZH[i % len(ZH)], 0.05, INK, lineHeight=1.15),
            brand([0.06, 0.95, 0.55, 0.03], 0.012, i, align="left", line="{{studio}}  ·  {{set}}")],
            [deco("line-01", [0.06, 0.6, 0.55, 0.01], INK)], ["poster", "triển lãm", "Trung"])
    # P4 photo diary: EN title, CJK subtitle, exif line, frame counter
    for i in range(12):
        ko_or_zh = km[i % len(km)] if i % 2 == 0 else zm[i % len(zm)]
        font = KR[i % len(KR)] if i % 2 == 0 else ZH[i % len(ZH)]
        emit_text("Nhật ký ảnh", 2.4, [
            txt([0, 0.0, 0.7, 0.36], ["A Photo Diary", "Light & Shadow", "Shot on Film", "Frame by Frame", "Slow Days", "Soft Light"][i % 6], SERIF[i % len(SERIF)], 0.28, INK, align="left"),
            txt([0, 0.4, 0.7, 0.22], ko_or_zh[0], font, 0.15, CHARCOAL, align="left", letterSpacingPct=10),
            txt([0, 0.76, 0.7, 0.16], ["f/1.8  ·  1/250s  ·  ISO 200", "35MM  ·  F/2.0  ·  1/125", "ISO 400  ·  f/2.8  ·  1/500s"][i % 3], SANS[i % len(SANS)], 0.08, GREY, align="left", letterSpacingPct=20),
            txt([0.72, 0.0, 0.28, 0.2], f"No.{i + 1:02d}", SANS[(i + 1) % len(SANS)], 0.1, GREY, align="right", letterSpacingPct=20),
            txt([0.72, 0.76, 0.28, 0.16], "{{date}}", STAMP[0], 0.1, STAMP_ORANGE, align="right")],
            [deco("line-01", [0, 0.68, 1, 0.02], LIGHT)], ["nhật ký ảnh", "Hàn" if i % 2 == 0 else "Trung"])
    # P5 classical Chinese quote card: quote, translation, author
    for i, (zh_q, en_q, author) in enumerate(zq):
        vertical = i % 3 == 2 and len(zh_q.replace(" ", "")) <= 8
        if vertical:
            emit_text(zh_q, 0.6, [
                txt([0.3, 0.02, 0.4, 0.78], "\n".join(c for c in zh_q if c != " "), ZH[i % len(ZH)], 0.08, INK, lineHeight=1.2),
                txt([0.05, 0.84, 0.9, 0.06], en_q, SERIF[i % len(SERIF)], 0.025, GREY),
                txt([0.05, 0.92, 0.9, 0.05], "— " + author, ZH[0], 0.02, GREY)], tags=["trích dẫn", "Trung"])
        else:
            emit_text(zh_q, 2.4, [
                txt([0, 0.04, 1, 0.42], zh_q.replace(" ", "，"), ZH[i % len(ZH)], 0.17, INK, letterSpacingPct=8),
                txt([0.08, 0.52, 0.84, 0.2], en_q, SERIF[(i + 2) % len(SERIF)], 0.075, GREY),
                txt([0, 0.78, 1, 0.14], "— " + author, ZH[0], 0.065, GREY)], tags=["trích dẫn", "Trung"])
    # P6 Korean mood card, asymmetric left with hairline
    for i, (k, e) in enumerate(km):
        emit_text(k, 2.6, [
            txt([0.08, 0.06, 0.9, 0.4], k, KR[i % len(KR)], 0.28, INK, align="left"),
            txt([0.08, 0.5, 0.9, 0.18], e, SERIF[i % len(SERIF)], 0.11, GREY, align="left"),
            txt([0.08, 0.76, 0.9, 0.16], "{{bride}} & {{groom}} · {{date}}", SANS[i % len(SANS)], 0.075, GREY, align="left", letterSpacingPct=20)],
            [deco("line-06", [0.0, 0.08, 0.012, 0.82], INK)], ["trích dẫn", "Hàn", "cảm xúc"])
    # P7 Chinese mood stamp: big 2-4 char mood + small English
    for i, (z, e) in enumerate(zm):
        emit_text(z, 1.8, [
            txt([0, 0.04, 1, 0.56], z, ZH[i % len(ZH)], 0.42, INK, letterSpacingPct=15),
            txt([0, 0.66, 1, 0.14], e.upper(), SANS[i % len(SANS)], 0.06, GREY, letterSpacingPct=45),
            txt([0, 0.82, 1, 0.12], "{{date}}", SANS[(i + 3) % len(SANS)], 0.05, LIGHT, letterSpacingPct=50)], tags=["Trung", "cảm xúc"])
    # P8 roll / frame film label
    for i in range(6):
        emit_text("Nhãn cuộn phim", 3.6, [
            txt([0, 0.05, 0.5, 0.4], f"ROLL {i + 1:02d}", STAMP[0], 0.3, STAMP_ORANGE if i % 2 == 0 else CHARCOAL, align="left", letterSpacingPct=15),
            txt([0.5, 0.05, 0.5, 0.4], f"FRAME {(i * 7) % 36 + 1:02d}", STAMP[0], 0.3, STAMP_ORANGE if i % 2 == 0 else CHARCOAL, align="right", letterSpacingPct=15),
            txt([0, 0.6, 1, 0.3], ["COLOR NEGATIVE 400  ·  35MM", "BLACK & WHITE  ·  ISO 100", "SHOT ON FILM  ·  DEVELOPED WITH LOVE"][i % 3], SANS[i % len(SANS)], 0.14, GREY, letterSpacingPct=35)],
            tags=["nhật ký ảnh", "phim"])

    # ===== refined minimal set: small type, generous space, hairlines, studio signature
    T = ["tối giản", "thương hiệu"]
    # M1 museum wall label: title, CJK line, date/venue, signature
    labels = list(zip(ep[:10], [km[i % len(km)] if i % 2 else zm[i % len(zm)] for i in range(10)]))
    for i, (title, (cjk, _)) in enumerate(labels):
        font = KR[i % len(KR)] if i % 2 else ZH[i % len(ZH)]
        emit_text(title + " (nhãn triển lãm)", 1.8, [
            txt([0.08, 0.1, 0.84, 0.2], title, SERIF[i % len(SERIF)], 0.16, INK, align="left"),
            txt([0.08, 0.33, 0.84, 0.12], cjk, font, 0.08, CHARCOAL, align="left", letterSpacingPct=12),
            txt([0.08, 0.5, 0.84, 0.1], "{{date}}  ·  {{venue}}", SANS[i % len(SANS)], 0.055, GREY, align="left", letterSpacingPct=20),
            brand([0.08, 0.8, 0.84, 0.08], 0.05, i, align="left")],
            [deco("line-01", [0.08, 0.7, 0.2, 0.01], LIGHT)], T + ["nhãn"])
    # M2 whisper: one lowercase line, tiny signature far below
    for i, p in enumerate(en[24:34] if len(en) >= 34 else en[:10]):
        emit_text(p + " (thì thầm)", 4.0, [
            txt([0.1, 0.12, 0.8, 0.4], p.lower(), SERIF[(i + 1) % len(SERIF)], 0.26, INK),
            brand([0.1, 0.78, 0.8, 0.12], 0.08, i + 1)], tags=T)
    # M3 index line: No. / names / date with signature underneath
    for i in range(8):
        emit_text("Dòng chỉ mục", 5.0, [
            txt([0.0, 0.1, 0.18, 0.4], f"No.{i + 1:02d}", SANS[i % len(SANS)], 0.2, GREY, align="left", letterSpacingPct=20),
            txt([0.2, 0.04, 0.6, 0.5], "{{bride}} & {{groom}}", SERIF[i % len(SERIF)], 0.3, INK),
            txt([0.82, 0.1, 0.18, 0.4], "{{date}}", SANS[(i + 1) % len(SANS)], 0.2, GREY, align="right", letterSpacingPct=20),
            brand([0.2, 0.75, 0.6, 0.18], 0.12, i + 2)],
            [deco("line-01", [0.0, 0.62, 1.0, 0.03], LIGHT)], T + ["tạp chí"])
    # M4 stacked hairline: tiny label / CJK / tiny signature
    for i in range(10):
        cjk, en_t = (zm[(i + 5) % len(zm)] if i % 2 == 0 else km[(i + 5) % len(km)])
        font = ZH[i % len(ZH)] if i % 2 == 0 else KR[i % len(KR)]
        emit_text(cjk + " (tối giản)", 2.0, [
            txt([0.1, 0.06, 0.8, 0.1], en_t.upper(), SANS[i % len(SANS)], 0.06, GREY, letterSpacingPct=60),
            txt([0.1, 0.26, 0.8, 0.34], cjk, font, 0.2, INK, letterSpacingPct=20),
            brand([0.1, 0.82, 0.8, 0.1], 0.055, i + 3)],
            [deco("line-01", [0.44, 0.2, 0.12, 0.01], LIGHT), deco("line-01", [0.44, 0.72, 0.12, 0.01], LIGHT)], T + ["Trung" if i % 2 == 0 else "Hàn"])
    # M5 corner signature: names left, signature right, hairline between
    for i in range(8):
        emit_text("Chữ ký góc", 6.0, [
            txt([0.0, 0.15, 0.48, 0.6], "{{bride}} & {{groom}}" if i % 2 else "{{brideInitial}} & {{groomInitial}}  —  {{date}}",
                SERIF[(i + 2) % len(SERIF)], 0.36, INK, align="left"),
            brand([0.55, 0.36, 0.45, 0.22], 0.11, i + 4, align="right", line=SHORT_BRAND[i % len(SHORT_BRAND)])],
            [deco("line-01", [0.5, 0.45, 0.04, 0.03], LIGHT)], T)
    # M6 date first: light large date, tiny names and signature
    for i in range(8):
        emit_text("Ngày là tiêu đề", 2.8, [
            txt([0.0, 0.02, 1.0, 0.5], "{{date}}", SERIF[(i + 3) % len(SERIF)], 0.34, CHARCOAL if i % 2 else INK, letterSpacingPct=6),
            txt([0.0, 0.58, 1.0, 0.14], "{{bride}}  &  {{groom}}", SANS[i % len(SANS)], 0.08, GREY, uppercase=True, letterSpacingPct=50),
            brand([0.0, 0.84, 1.0, 0.1], 0.06, i + 5)], tags=T)
    # M7 vertical CJK spine with tiny caption
    for i in range(8):
        cjk = (zm if i % 2 == 0 else km)[(i * 3) % len(zm if i % 2 == 0 else km)][0].replace(" ", "")[:6]
        font = ZH[i % len(ZH)] if i % 2 == 0 else KR[i % len(KR)]
        emit_text(cjk + " (dọc tối giản)", 0.4, [
            txt([0.2, 0.04, 0.6, 0.72], "\n".join(cjk), font, 0.07, INK, lineHeight=1.3),
            txt([0.0, 0.84, 1.0, 0.04], "{{date}}", SANS[i % len(SANS)], 0.018, GREY, letterSpacingPct=40),
            brand([0.0, 0.92, 1.0, 0.04], 0.014, 2)],
            [deco("line-01", [0.45, 0.8, 0.1, 0.004], LIGHT)], T + ["dọc"])
    # M8 Korean caption, left aligned, small serif English underneath
    for i, (k, e) in enumerate(km[:10]):
        emit_text(k + " (chú thích)", 3.6, [
            txt([0.04, 0.08, 0.92, 0.36], k, KR[i % len(KR)], 0.22, INK, align="left"),
            txt([0.04, 0.5, 0.92, 0.18], e, SERIF[i % len(SERIF)], 0.11, GREY, align="left"),
            brand([0.04, 0.8, 0.92, 0.12], 0.07, i + 6, align="left")], tags=T + ["Hàn"])
    # M9 centered names in small caps with dot separators and signature
    for i in range(8):
        emit_text("Tên chữ nhỏ", 4.2, [
            txt([0.1, 0.1, 0.8, 0.3], "{{bride}}   ·   {{groom}}", SERIF[(i + 4) % len(SERIF)], 0.2, INK, uppercase=True, letterSpacingPct=30),
            txt([0.1, 0.46, 0.8, 0.16], "{{venue}}  ·  {{date}}", SANS[i % len(SANS)], 0.09, GREY, letterSpacingPct=40),
            brand([0.1, 0.78, 0.8, 0.14], 0.08, i + 7)], tags=T + ["tên"])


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
            bottom = body[1] + body[3]
            emit({"id": tid(), "kind": "collage", "name": f"Dải phim {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "phim", "behind the scenes"],
                  "background": WHITE_BG, "slots": slots(cells, a),
                  "texts": [brand([0.1, bottom + (1 - bottom) * 0.3, 0.8, (1 - bottom) * 0.4], 0.012, count)]})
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
                           "border": 0.06, "borderColor": "#FFF3F3F3"})
            texts = [txt([0.1, 0.85, 0.8, 0.08], "{{bride}} & {{groom}}", SERIF[count % len(SCRIPT)], 0.05, INK)] if count < 4 else []
            texts.append(brand([0.1, 0.94, 0.8, 0.03], 0.012, count + v))
            emit({"id": tid(), "kind": "collage", "name": f"Polaroid {count} ảnh", "aspect": a, "tags": [f"{count} ảnh", "polaroid", "behind the scenes"],
                  "background": WHITE_BG, "slots": fr, "texts": texts})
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
              "texts": [txt([body[0], body[1] + body[3] * 0.69, body[2] * 0.42, body[3] * 0.14], PHRASES["en"][i * 3], SERIF[i % len(SCRIPT)], 0.06, INK, align="left"),
                        txt([body[0], body[1] + body[3] * 0.84, body[2] * 0.42, body[3] * 0.1], "{{bride}} & {{groom}}", SANS[i % len(SANS)], 0.024, TAUPE,
                            align="left", uppercase=True, letterSpacingPct=25),
                        brand([body[0], body[1] + body[3] + 0.004, body[2], 0.024], 0.011, i, align="right")]})
    # single photo with mat
    for i, a in enumerate(aspects):
        body = inset([0, 0, 1, 1], a, 0.08)
        bottom = body[1] + body[3]
        emit({"id": tid(), "kind": "collage", "name": "Một ảnh có viền", "aspect": a, "tags": ["1 ảnh"],
              "background": WHITE_BG,
              "slots": slots([body], a),
              "texts": [brand([0.1, bottom + (1 - bottom) * 0.3, 0.8, (1 - bottom) * 0.4], 0.012, i)]})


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
                  "texts": [txt([0.05, 1 - band_h + 0.02, 0.9, band_h * 0.55], "{{bride}} & {{groom}}", SERIF[count % len(SCRIPT)], band_h * 0.32, INK),
                            txt([0.05, 1 - band_h * 0.38, 0.9, band_h * 0.3], "{{date}}", SANS[count % len(SANS)], band_h * 0.12, TAUPE,
                                uppercase=True, letterSpacingPct=35)]})
            # names over photo
            cells = [[0, 0, 1, 1]] if count == 1 else split([0, 0, 1, 1], count, a, 0.008)
            emit({"id": tid(), "kind": "social", "name": f"{label} — chữ trên ảnh", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "slots": slots(cells, a),
                  "texts": [txt([0.06, 0.4, 0.88, 0.2], PHRASES["en"][count + 4], SERIF[(count + 2) % len(SCRIPT)], 0.09 if a > 0.7 else 0.06, WHITE,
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
                  "background": WHITE_BG,
                  "slots": slots(cells, a),
                  "texts": [txt(tr, PHRASES["en"][count * 3].upper() + "\n{{bride}} & {{groom}}", SERIF[count % len(SERIF)], 0.035 if a < 0.7 else 0.045, INK,
                                lineHeight=1.5),
                            brand([panel[0] + 0.03, panel[1] + panel[3] - 0.06, panel[2] - 0.06, 0.035] if a >= 0.8 else [0.06, 0.215, 0.88, 0.03],
                                  0.011 if a >= 0.8 else 0.009, count)]})
            # framed on texture
            body = inset([0, 0, 1, 0.82], a, 0.07)
            cells = [body] if count == 1 else split(body, count, a, 0.015)
            emit({"id": tid(), "kind": "social", "name": f"{label} — nền giấy", "aspect": a, "tags": [label, f"{count} ảnh"],
                  "background": WHITE_BG,
                  "slots": slots(cells, a),
                  "decorations": [deco("line-03", [0.3, 0.84, 0.4, 0.04 * a], GOLD)],
                  "texts": [txt([0.05, 0.85, 0.9, 0.09], PHRASES["en"][count * 5 % len(PHRASES["en"])], SERIF[(count + 5) % len(SCRIPT)], 0.05 if a > 0.7 else 0.04, INK),
                            brand([0.05, 0.95, 0.9, 0.03], 0.011, count + 1)]})
    # story extras (9:16): text-only announcements and 5-photo
    for i in range(12):
        a = 0.5625
        cells = split([0.06, 0.18, 0.88, 0.62], 2 + i % 4, a, 0.012)
        emit({"id": tid(), "kind": "social", "name": "Story — thông báo", "aspect": a, "tags": ["9:16", f"{len(cells)} ảnh"],
              "background": WHITE_BG,
              "slots": slots(cells, a, 0.03),
              "texts": [txt([0.06, 0.04, 0.88, 0.1], ["Save the Date", "Just Married", "Our Wedding", "The Wedding Of"][i % 4], SERIF[i % len(SCRIPT)], 0.05, INK),
                        txt([0.06, 0.83, 0.88, 0.06], "{{bride}} & {{groom}}", SERIF[i % len(SERIF)], 0.025, INK, uppercase=True, letterSpacingPct=20),
                        txt([0.06, 0.9, 0.88, 0.04], "{{date}} · {{venue}}", SANS[i % len(SANS)], 0.015, TAUPE, letterSpacingPct=20),
                        brand([0.06, 0.95, 0.88, 0.025], 0.01, i)]})


def poster_templates():
    ep, zm, km = PHRASES["en_photo"], PHRASES["zh_mood"], PHRASES["ko_mood"]
    n = 0

    def sid():
        nonlocal n
        n += 1
        return f"social-poster-{n:02d}"

    for label, a in {"4:5": 0.8, "9:16": 0.5625, "1:1": 1.0}.items():
        pool = [t for t in ep if len(t) <= 12] if a < 0.7 else ep  # narrow story format: short titles, no orphan words
        for v in range(6):
            title = pool[(v * 3 + int(a * 10)) % len(pool)]
            cjk, font = (zm[v % len(zm)][0], ZH[v % len(ZH)]) if v % 2 == 0 else (km[v % len(km)][0], KR[v % len(KR)])
            top = v % 3 == 0
            texts = [
                txt([0.06, 0.05 if top else 0.6, 0.88, 0.14], title.upper() if v % 2 else title, (CONDENSED + SERIF)[v % 6], 0.09 if a < 1 else 0.11, WHITE,
                    letterSpacingPct=4, shadow=True, shadowColor="#40000000", shadowBlur=2),
                txt([0.06, 0.2 if top else 0.75, 0.88, 0.05], cjk, font, 0.03, WHITE, letterSpacingPct=20, shadow=True, shadowColor="#40000000", shadowBlur=2),
                txt([0.06, 0.88, 0.88, 0.03], "{{bride}}  ·  {{groom}}  ·  {{date}}", SANS[v % len(SANS)], 0.016, WHITE, uppercase=True, letterSpacingPct=40,
                    shadow=True, shadowColor="#40000000", shadowBlur=1.5),
                txt([0.12, 0.92, 0.76, 0.05], "A {{studio}} film  ·  shot at {{set}}  ·  in memory of this day",
                    CONDENSED[v % len(CONDENSED)], 0.011, WHITE, uppercase=True, lineHeight=1.3, letterSpacingPct=20,
                    shadow=True, shadowColor="#40000000", shadowBlur=1.5)]
            emit({"id": sid(), "kind": "social", "name": f"{label} — poster phim", "aspect": a, "tags": [label, "1 ảnh", "poster"],
                  "background": WHITE_BG, "slots": slots([[0, 0, 1, 1]], a), "texts": texts})
    # collage: photo with white poster margin below
    for i in range(10):
        a = [0.707, 0.8][i % 2]
        title = ep[(i * 5) % len(ep)]
        cjk, font = (zm[i % len(zm)][0], ZH[i % len(ZH)]) if i % 2 == 0 else (km[i % len(km)][0], KR[i % len(KR)])
        frame = inset([0, 0, 1, 0.74], a, 0.06)
        emit({"id": f"collage-poster-{i + 1:02d}", "kind": "collage", "name": "Poster ảnh nền trắng", "aspect": a, "tags": ["1 ảnh", "poster"],
              "background": WHITE_BG, "slots": slots([frame], a),
              "texts": [txt([0.06, 0.77, 0.6, 0.07], title, SERIF[i % len(SERIF)], 0.04, INK, align="left"),
                        txt([0.06, 0.85, 0.6, 0.04], cjk, font, 0.02, GREY, align="left", letterSpacingPct=15),
                        txt([0.66, 0.77, 0.28, 0.04], "{{date}}", SANS[i % len(SANS)], 0.014, GREY, align="right", letterSpacingPct=40),
                        txt([0.06, 0.92, 0.55, 0.04], "{{bride}} & {{groom}}  ·  {{venue}}", SANS[(i + 2) % len(SANS)], 0.012, GREY,
                            align="left", uppercase=True, letterSpacingPct=30),
                        brand([0.62, 0.92, 0.32, 0.04], 0.011, i, align="right", line=SHORT_BRAND[i % len(SHORT_BRAND)])]})


def minimal_photo_templates():
    """Gallery-style layouts: small photos, wide white margins, small captions and a studio signature."""
    ep, zm, km = PHRASES["en_photo"], PHRASES["zh_mood"], PHRASES["ko_mood"]
    T = ["tối giản", "thương hiệu"]
    n = {"collage": 0, "social": 0}

    def mid(kind):
        n[kind] += 1
        return f"{kind}-minimal-{n[kind]:02d}"

    def box(cx, cy, w_mm_ratio, photo_aspect, page_aspect, height):
        """Photo rect centred at (cx, cy) with given normalized height and photo aspect (w/h) on a page of page_aspect."""
        h = height
        w = h * photo_aspect / page_aspect
        return [cx - w / 2, cy - h / 2, w, h]

    def cjk_pick(i):
        return (zm[i % len(zm)][0], ZH[i % len(ZH)]) if i % 2 == 0 else (km[i % len(km)][0], KR[i % len(KR)])

    def caption(kind, i, a, y, x0=0.12, x1=0.88, size=1.0):
        w = x1 - x0
        pool = ep if w >= 0.6 else [t for t in ep if len(t) <= 12]  # narrow caption: short titles stay on one line
        title = pool[(i * 7 + 3) % len(pool)]
        cjk, font = cjk_pick(i)
        return [txt([x0, y, w * 0.62, 0.045], title, SERIF[i % len(SERIF)], 0.028 * size, INK, align="left"),
                txt([x0, y + 0.05, w * 0.62, 0.03], cjk, font, 0.016 * size, GREY, align="left", letterSpacingPct=15),
                txt([x0 + w * 0.62, y + 0.005, w * 0.38, 0.03], "{{date}}", SANS[i % len(SANS)], 0.012 * size, GREY, align="right", letterSpacingPct=40)]

    pages = {"collage": [0.8, 1.0, 0.707, 1.25], "social": [0.8, 1.0, 0.5625]}
    for kind, aspects in pages.items():
        for ai, a in enumerate(aspects):
            # G1 gallery single: one photo with very wide margins, caption block, signature
            for v, pa in enumerate([0.8, 1.5]):
                i = ai * 2 + v
                h = 0.52 if pa < 1 else 0.4
                if a < 0.7:
                    h *= 0.8
                r = box(0.5, 0.4, 0, pa, a, h)
                if r[2] > 0.72:
                    s = 0.72 / r[2]
                    r = box(0.5, 0.4, 0, pa, a, h * s)
                y = r[1] + r[3] + 0.05
                emit({"id": mid(kind), "kind": kind, "name": "Một ảnh kiểu triển lãm", "aspect": a, "tags": T + ["1 ảnh"],
                      "slots": slots([r], a),
                      "texts": caption(kind, i, a, y, r[0], r[0] + r[2]) + [brand([0.1, 0.93, 0.8, 0.03], 0.011, i)]})
            # G2 offset pair: smaller photo high-left, larger photo low-right, frame numbers
            i = ai + 3
            h1, h2 = 0.3, 0.38
            if a < 0.7:
                h1, h2 = 0.24, 0.3
            r1 = box(0.33, 0.27, 0, 0.8, a, h1)
            r2 = box(0.64, 0.6, 0, 0.8, a, h2)
            emit({"id": mid(kind), "kind": kind, "name": "Hai ảnh so le", "aspect": a, "tags": T + ["2 ảnh"],
                  "slots": slots([r1, r2], a),
                  "texts": [txt([r1[0], r1[1] + r1[3] + 0.012, r1[2], 0.025], "No.01", SANS[i % len(SANS)], 0.011, GREY, align="left", letterSpacingPct=30),
                            txt([r2[0], r2[1] + r2[3] + 0.012, r2[2], 0.025], "No.02", SANS[i % len(SANS)], 0.011, GREY, align="left", letterSpacingPct=30),
                            txt([0.1, 0.84, 0.5, 0.04], ep[(i * 5) % len(ep)], SERIF[i % len(SERIF)], 0.026, INK, align="left"),
                            brand([0.1, 0.93, 0.8, 0.03], 0.011, i, align="left")]})
            # G3 small row of three with one caption
            i = ai + 5
            k = 3
            if a >= 1.0:
                body = [0.12, 0.3, 0.76, 0.34]
                cells = grid(1, k, a, 0, 0.02, body)
            else:
                body = [0.22, 0.12, 0.56, 0.66] if a > 0.7 else [0.25, 0.12, 0.5, 0.64]
                cells = grid(k, 1, a, 0, 0.015, body)
            y = body[1] + body[3] + 0.04
            emit({"id": mid(kind), "kind": kind, "name": "Ba ảnh nhỏ", "aspect": a, "tags": T + ["3 ảnh"],
                  "slots": slots(cells, a),
                  "texts": caption(kind, i, a, y, body[0], body[0] + body[2]) + [brand([0.1, 0.93, 0.8, 0.03], 0.011, i)]})
            # G4 contact sheet: small grid with frame numbers and header
            i = ai + 7
            rows, cols = (3, 3) if a >= 0.8 else (4, 2)
            body = [0.1, 0.16, 0.8, 0.62] if a >= 0.8 else [0.14, 0.14, 0.72, 0.66]
            cells = grid(rows, cols, a, 0, 0.012, body)
            # shrink each cell to leave room for the frame number
            frames, texts = [], []
            for j, c in enumerate(cells):
                f = [c[0], c[1], c[2], c[3] * 0.84]
                frames.append(f)
                texts.append(txt([c[0], c[1] + c[3] * 0.86, c[2], c[3] * 0.12], f"{j + 1:02d}", STAMP[0], 0.009, GREY, align="left"))
            texts += [txt([0.1, 0.05, 0.5, 0.05], "Contact Sheet", SERIF[i % len(SERIF)], 0.024, INK, align="left"),
                      txt([0.5, 0.065, 0.4, 0.03], "{{date}}", SANS[i % len(SANS)], 0.011, GREY, align="right", letterSpacingPct=40),
                      brand([0.1, 0.92, 0.8, 0.03], 0.01, i)]
            area = sum(f[2] * f[3] for f in frames)
            if area > 0.7:
                continue
            emit({"id": mid(kind), "kind": kind, "name": "Tờ thử ảnh", "aspect": a, "tags": T + [f"{len(frames)} ảnh", "behind the scenes"],
                  "slots": slots(frames, a), "texts": texts})
            # G5 quote card with small photo: CJK quote first, photo below
            for v in range(2):
                i = ai * 2 + v + 9
                cjk, font = cjk_pick(i + 1)
                h = 0.38 if a < 0.7 else 0.42
                r = box(0.5, 0.58, 0, [0.8, 1.25][v], a, h)
                if r[2] > 0.7:
                    s = 0.7 / r[2]
                    r = box(0.5, 0.58, 0, [0.8, 1.25][v], a, h * s)
                emit({"id": mid(kind), "kind": kind, "name": "Câu chữ + ảnh nhỏ", "aspect": a, "tags": T + ["1 ảnh", "trích dẫn"],
                      "slots": slots([r], a),
                      "texts": [txt([0.1, 0.12, 0.8, 0.08], cjk, font, 0.04 if a > 0.7 else 0.03, INK, letterSpacingPct=15),
                                txt([0.1, 0.22, 0.8, 0.04], ep[(i * 3) % len(ep)].upper(), SANS[i % len(SANS)], 0.012, GREY, letterSpacingPct=55),
                                brand([0.1, 0.93, 0.8, 0.03], 0.011, i)]})


# --------------------------------------------------------------------------- wedding-day reportage (phóng sự cưới)
def reportage_templates():
    """Documentary wedding-day layouts: hour stamps, chapters, three-frame sequences, timelines, viewfinder marks."""
    M = PHRASES["reportage_moments"]
    TT = PHRASES["reportage_titles"]
    T = ["phóng sự"]
    n = {}

    def rid(kind):
        n[kind] = n.get(kind, 0) + 1
        return f"{kind}-reportage-{n[kind]:02d}"

    def cjk(i, zh, ko):
        return (zh, ZH[i % len(ZH)]) if i % 2 == 0 else (ko, KR[i % len(KR)])

    def fit_rect(svg, x, y, w, page_aspect):
        """Top-left anchored rect of width w keeping the ornament's own aspect on a page of page_aspect."""
        a = DECOS[svg]["aspect"]
        return [x, y, w, w * page_aspect / a]

    def viewfinder_in(r, page_aspect, pad=0.06):
        """Viewfinder brackets (3:2) centred inside photo rect r."""
        rw, rh = r[2] * (1 - 2 * pad), r[3] * (1 - 2 * pad)
        a = DECOS["reportage-01"]["aspect"]
        if rw * page_aspect / rh > a:
            rw = rh * a / page_aspect
        else:
            rh = rw * page_aspect / a
        cx, cy = r[0] + r[2] / 2, r[1] + r[3] / 2
        return [cx - rw / 2, cy - rh / 2, rw, rh]

    def emit_t(name, aspect, texts, decos=(), tags=()):
        emit({"id": rid("text"), "kind": "text", "name": name, "aspect": aspect, "tags": T + list(tags),
              "texts": texts, "decorations": list(decos)})

    # ===================== text decor
    # RT1 hour chapter: big time, moment, CJK, timeline tick
    for i, (hm, en, zh, ko) in enumerate(M):
        c, font = cjk(i, zh, ko)
        a = 2.6
        emit_t(f"{hm} {en}", a, [
            txt([0, 0.02, 1, 0.36], hm, SERIF[i % len(SERIF)], 0.3, INK, letterSpacingPct=4),
            txt([0, 0.47, 1, 0.16], en, SANS[i % len(SANS)], 0.1, CHARCOAL, uppercase=True, letterSpacingPct=45),
            txt([0, 0.66, 1, 0.14], c, font, 0.085, GREY, letterSpacingPct=20),
            brand([0, 0.87, 1, 0.09], 0.055, i)],
            [deco("reportage-03", deco_rect_centered("reportage-03", 0.5, 0.42, 0.34, a), LIGHT)], ["giờ"])
    # RT2 chapter title, left aligned
    chapters = [M[k] for k in (0, 1, 4, 6, 7, 10, 12, 13, 14, 15, 17, 18)]
    for i, (hm, en, zh, ko) in enumerate(chapters):
        a = 2.2
        emit_t(f"Chapter {i + 1:02d} · {en}", a, [
            txt([0.06, 0.08, 0.6, 0.1], f"CHAPTER {i + 1:02d}", SANS[i % len(SANS)], 0.065, GREY, align="left", letterSpacingPct=60),
            txt([0.06, 0.22, 0.88, 0.32], en, SERIF[(i + 1) % len(SERIF)], 0.24, INK, align="left"),
            txt([0.06, 0.66, 0.6, 0.1], "{{date}}  ·  " + hm, SANS[(i + 1) % len(SANS)], 0.06, GREY, align="left", letterSpacingPct=30),
            brand([0.5, 0.84, 0.44, 0.09], 0.05, i, align="right", line=SHORT_BRAND[i % len(SHORT_BRAND)])],
            [deco("line-01", [0.06, 0.6, 0.12, 0.012], LIGHT)], ["chương"])
    # RT3 documentary title inside viewfinder brackets (box 3:2 = ornament aspect)
    for i, (en, zh, ko) in enumerate(TT):
        c, font = cjk(i, zh, ko)
        emit_t(en + " (khung ngắm)", 1.5, [
            txt([0.12, 0.16, 0.76, 0.08], en, CONDENSED[i % len(CONDENSED)], 0.05, CHARCOAL, uppercase=True, letterSpacingPct=40),
            txt([0.12, 0.32, 0.76, 0.22], "{{bride}} & {{groom}}", SERIF[i % len(SERIF)], 0.12, INK),
            txt([0.12, 0.57, 0.76, 0.08], c, font, 0.05, GREY, letterSpacingPct=20),
            txt([0.12, 0.7, 0.76, 0.06], "{{date}}  ·  06:30 - 22:00", SANS[i % len(SANS)], 0.035, GREY, letterSpacingPct=30),
            brand([0.12, 0.8, 0.76, 0.05], 0.03, i)],
            [deco("reportage-08", [0, 0, 1, 1], GREY)], ["khung ngắm"])
    # RT4 CJK reportage label (본식 스냅 / 婚礼纪实)
    for i, (en, zh, ko) in enumerate(TT):
        c, font = (ko, KR[i % len(KR)]) if i % 2 == 0 else (zh, ZH[i % len(ZH)])
        emit_t(c + " (nhãn phóng sự)", 3.0, [
            txt([0.04, 0.06, 0.92, 0.42], c, font, 0.3, INK, letterSpacingPct=15),
            txt([0.04, 0.54, 0.92, 0.14], en, SERIF[i % len(SERIF)], 0.1, CHARCOAL),
            txt([0.04, 0.72, 0.92, 0.1], "{{date}}  ·  07:00 - 22:00", SANS[i % len(SANS)], 0.065, GREY, letterSpacingPct=35),
            brand([0.04, 0.86, 0.92, 0.09], 0.055, i + 2)], tags=["Hàn" if i % 2 == 0 else "Trung"])
    # RT5 camera date stamp: orange digital stamp with record dot
    for i, k in enumerate((1, 3, 5, 6, 7, 10, 13, 14, 15, 17)):
        hm, en, zh, ko = M[k]
        a = 4.0
        emit_t(f"Tem máy ảnh {hm}", a, [
            txt([0.1, 0.08, 0.86, 0.42], "{{date}}  " + hm, STAMP[0], 0.3, STAMP_ORANGE, align="left", letterSpacingPct=10),
            txt([0.1, 0.58, 0.86, 0.2], en, SANS[i % len(SANS)], 0.14, GREY, align="left", uppercase=True, letterSpacingPct=45),
            brand([0.1, 0.82, 0.86, 0.13], 0.09, i, align="left", line=SHORT_BRAND[i % len(SHORT_BRAND)])],
            [deco("reportage-07", fit_rect("reportage-07", 0.02, 0.17, 0.06, a), STAMP_ORANGE)], ["tem ngày", "phim"])
    # RT6 the whole day as a vertical timeline
    for i in range(4):
        picks = [M[k] for k in [(0, 4, 6, 7, 13, 14), (1, 5, 7, 10, 14, 18), (2, 6, 11, 12, 15, 17), (0, 3, 9, 13, 16, 18)][i]]
        a = 0.62
        body = "\n".join(f"{hm}     {en}" for hm, en, _, _ in picks)
        emit_t("Dòng thời gian cả ngày", a, [
            txt([0.12, 0.04, 0.8, 0.08], ["The Day", "Our Day", "Timeline", "Hour by Hour"][i], SERIF[i % len(SERIF)], 0.06, INK, align="left"),
            txt([0.12, 0.13, 0.8, 0.04], "{{date}}", SANS[i % len(SANS)], 0.018, GREY, align="left", letterSpacingPct=40),
            txt([0.2, 0.2, 0.74, 0.5], body, SANS[(i + 1) % len(SANS)], 0.03, CHARCOAL, align="left", lineHeight=2.4),
            brand([0.12, 0.92, 0.8, 0.04], 0.014, i, align="left")],
            [deco("reportage-04", fit_rect("reportage-04", 0.1, 0.2, 0.5 * 0.05 / a, a), LIGHT)], ["dòng thời gian"])

    # ===================== photo layouts (collage + social)
    def stamp(r, hm, color=WHITE, size=0.016, align="right"):
        return txt([r[0] + r[2] * 0.05, r[1] + r[3] * 0.88, r[2] * 0.9, r[3] * 0.08], hm, STAMP[0], size, color, align=align,
                   letterSpacingPct=10)

    def label_under(r, text, size=0.011, align="left", color=GREY, font=None):
        return txt([r[0], r[1] + r[3] + 0.008, r[2], 0.03], text, font or SANS[0], size, color, align=align, letterSpacingPct=30)

    def emit_p(kind, name, a, frames, texts, decos=(), tags=()):
        emit({"id": rid(kind), "kind": kind, "name": name, "aspect": a, "tags": T + list(tags),
              "slots": slots(frames, a), "texts": texts, "decorations": list(decos)})

    seqs = [(14, "First Dance"), (15, "Cake & Toast"), (11, "Exchange of Rings"), (6, "Tea Ceremony")]
    for kind, aspects in (("collage", [1.414, 1.25, 1.0, 0.8, 0.707]), ("social", [0.8, 1.0, 0.5625])):
        for ai, a in enumerate(aspects):
            i = ai + (0 if kind == "collage" else 7)
            # 1. three-frame sequence with seconds-apart stamps
            for v in range(2 if kind == "collage" else 1):
                k, title = seqs[(ai + v) % len(seqs)]
                hm = M[k][0]
                h, m_ = hm.split(":")
                if a >= 1.0:
                    body = [0.06, 0.26, 0.88, 0.44]
                    cells = grid(1, 3, a, 0, 0.012, body)
                else:
                    body = [0.14, 0.14, 0.72, 0.66] if a > 0.6 else [0.18, 0.16, 0.64, 0.62]
                    cells = grid(3, 1, a, 0, 0.012, body)
                texts = [txt([0.06, 0.06 if a >= 1 else 0.05, 0.6, 0.06], title, SERIF[i % len(SERIF)], 0.034, INK, align="left"),
                         txt([0.06, 0.12 if a >= 1 else 0.095, 0.6, 0.03], "SEQUENCE · 3 FRAMES", SANS[i % len(SANS)], 0.011, GREY, align="left", letterSpacingPct=50),
                         brand([0.06, 0.93, 0.88, 0.03], 0.011, i + v)]
                for j, c in enumerate(cells):
                    texts.append(stamp(c, f"{h}:{int(m_) + j:02d}", WHITE, 0.012))
                emit_p(kind, f"Chuỗi 3 khoảnh khắc · {title}", a, cells, texts,
                       [deco("reportage-03", deco_rect_centered("reportage-03", 0.5, body[1] + body[3] + 0.04, 0.4, a), LIGHT)],
                       ["3 ảnh", "chuỗi"])
            # 2. day timeline grid with an hour label under each frame
            rows, cols = (2, 4) if a >= 1.3 else (3, 3) if a >= 0.95 else (3, 2) if a > 0.6 else (4, 2)
            top = 0.2 if a >= 1 else 0.17
            body = [0.07, top, 0.86, 0.68 - (0.04 if a < 0.6 else 0)]
            cells = grid(rows, cols, a, 0, 0.03, body)
            frames, texts = [], []
            order = [0, 1, 4, 6, 7, 10, 12, 14, 15, 18]
            for j, c in enumerate(cells):
                f_ = [c[0], c[1], c[2], c[3] * 0.82]
                frames.append(f_)
                hm, en = M[order[j % len(order)]][:2]
                texts.append(txt([c[0], c[1] + c[3] * 0.84, c[2], c[3] * 0.14], f"{hm}  {en}", SANS[i % len(SANS)], 0.0105, GREY, align="left", letterSpacingPct=20))
            texts += [txt([0.07, 0.04, 0.6, 0.07], "The Wedding Day", SERIF[(i + 2) % len(SERIF)], 0.036, INK, align="left"),
                      txt([0.07, 0.11, 0.6, 0.03], "{{bride}} & {{groom}}  ·  {{date}}", SANS[i % len(SANS)], 0.012, GREY, align="left", letterSpacingPct=30),
                      brand([0.5, 0.93, 0.43, 0.03], 0.0105, i, align="right", line=SHORT_BRAND[i % len(SHORT_BRAND)])]
            emit_p(kind, "Lưới dòng thời gian", a, frames, texts,
                   [deco("reportage-03", fit_rect("reportage-03", 0.07, 0.155 if a >= 1 else 0.14, 0.3, a), LIGHT)],
                   [f"{len(frames)} ảnh", "dòng thời gian"])
            # 3. viewfinder single: photo with brackets, REC dot and time on the image
            r = [0.08, 0.08, 0.84, 0.72] if a < 1.2 else [0.06, 0.08, 0.88, 0.7]
            k = [13, 10, 6, 14, 1, 7, 18, 4][(ai + (3 if kind == "social" else 0)) % 8]
            hm, en, zh, ko = M[k]
            c, font = cjk(i, zh, ko)
            vf = viewfinder_in(r, a)
            emit_p(kind, f"Khung ngắm · {en}", a, [r], [
                txt([vf[0] + vf[2] * 0.08, vf[1] + vf[3] * 0.06, vf[2] * 0.4, 0.03], "REC", STAMP[0], 0.013, WHITE, align="left", letterSpacingPct=20),
                txt([vf[0] + vf[2] * 0.5, vf[1] + vf[3] * 0.06, vf[2] * 0.44, 0.03], "{{date}}  " + hm, STAMP[0], 0.013, WHITE, align="right", letterSpacingPct=10),
                txt([0.08, 0.83, 0.6, 0.05], en, SERIF[i % len(SERIF)], 0.03, INK, align="left"),
                txt([0.08, 0.885, 0.6, 0.03], c, font, 0.014, GREY, align="left", letterSpacingPct=15),
                brand([0.5, 0.93, 0.42, 0.03], 0.0105, i, align="right", line=SHORT_BRAND[(i + 1) % len(SHORT_BRAND)])],
                [deco("reportage-01", vf, WHITE),
                 deco("reportage-07", fit_rect("reportage-07", vf[0] + vf[2] * 0.035, vf[1] + vf[3] * 0.062, 0.03, a), STAMP_ORANGE)],
                ["1 ảnh", "khung ngắm"])
        # 4. hero + contact strip (collage) / carousel cover and chapter slides (social)
        if kind == "collage":
            for ai, a in enumerate([0.8, 0.707, 1.414]):
                i = ai + 3
                if a < 1:
                    hero = [0.07, 0.07, 0.86, 0.58]
                    strip = grid(1, 4, a, 0, 0.012, [0.07, 0.72, 0.86, 0.15])
                else:
                    hero = [0.05, 0.08, 0.56, 0.8]
                    strip = grid(4, 1, a, 0, 0.012, [0.65, 0.08, 0.3, 0.8])
                texts = [txt([s[0], s[1] + s[3] + 0.004, s[2], 0.02], f"{j + 1:02d}A", STAMP[0], 0.009, GREY, align="left") for j, s in enumerate(strip)]
                texts += [txt([0.07, 0.905 if a < 1 else 0.9, 0.6, 0.04], "Behind the Frames", SERIF[i % len(SERIF)], 0.026, INK, align="left"),
                          brand([0.55, 0.92, 0.38, 0.03], 0.0105, i, align="right", line=SHORT_BRAND[i % len(SHORT_BRAND)])]
                decos = [deco("reportage-05", fit_rect("reportage-05", 0.07, 0.68, 0.86, a), LIGHT)] if a < 1 else []
                emit_p("collage", "Ảnh lớn + dải phim", a, [hero] + strip, texts, decos + [deco("reportage-02", [hero[0] - 0.02, hero[1] - 0.02 * a, hero[2] + 0.04, hero[3] + 0.04 * a], LIGHT)],
                       ["5 ảnh", "phim", "behind the scenes"])
            # 5. wedding-day journal front page
            for ai, a in enumerate([0.707, 0.8]):
                i = ai + 5
                hero = [0.06, 0.2, 0.88, 0.44]
                smalls = grid(1, 2, a, 0, 0.02, [0.06, 0.72, 0.5, 0.18])
                emit_p("collage", "Trang nhật báo ngày cưới", a, [hero] + smalls, [
                    txt([0.06, 0.035, 0.88, 0.08], "Wedding Day Journal", SERIF[i % len(SERIF)], 0.06, INK),
                    txt([0.06, 0.13, 0.88, 0.03], "VOL. 01  ·  {{date}}  ·  08:00 EDITION", SANS[i % len(SANS)], 0.011, GREY, letterSpacingPct=40),
                    txt([0.06, 0.655, 0.88, 0.05], "{{bride}} & {{groom}} said yes", SERIF[(i + 1) % len(SERIF)], 0.03, INK, align="left"),
                    txt([0.6, 0.72, 0.34, 0.14], "A day told in frames, from the first light of morning to the last song of the night.",
                        SERIF[(i + 2) % len(SERIF)], 0.014, CHARCOAL, align="left", lineHeight=1.5),
                    brand([0.06, 0.93, 0.88, 0.03], 0.0105, i)],
                    [deco("line-08", [0.06, 0.165, 0.88, 0.012], INK), deco("line-01", [0.06, 0.92, 0.88, 0.006], LIGHT)],
                    ["3 ảnh", "tạp chí"])
        else:
            for ai, a in enumerate([0.8, 1.0, 0.5625]):
                i = ai + 11
                # carousel cover
                r = [0.1, 0.27, 0.8, 0.5] if a >= 0.8 else [0.1, 0.25, 0.8, 0.5]
                emit_p("social", "Bìa carousel phóng sự", a, [r], [
                    txt([0.1, 0.07, 0.8, 0.09], "Wedding Day", SERIF[i % len(SERIF)], 0.06, INK),
                    txt([0.1, 0.17, 0.8, 0.04], "A DOCUMENTARY IN TEN FRAMES", SANS[i % len(SANS)], 0.013, GREY, letterSpacingPct=50),
                    txt([0.1, 0.8, 0.5, 0.04], "{{date}}  ·  06:30", STAMP[0], 0.014, STAMP_ORANGE, align="left"),
                    txt([0.6, 0.8, 0.3, 0.04], "01 / 10", SANS[i % len(SANS)], 0.013, GREY, align="right", letterSpacingPct=30),
                    brand([0.1, 0.93, 0.8, 0.03], 0.0105, i)],
                    [deco("mark-04", fit_rect("mark-04", 0.82, 0.86, 0.08, a), GREY)], ["1 ảnh", "carousel"])
                # chapter slides
                for v, k in enumerate((6, 14)):
                    hm, en, zh, ko = M[k]
                    c, font = cjk(i + v, zh, ko)
                    pair = grid(1, 2, a, 0, 0.02, [0.07, 0.3, 0.86, 0.5]) if a >= 0.8 else grid(2, 1, a, 0, 0.012, [0.1, 0.24, 0.8, 0.62])
                    emit_p("social", f"Slide chương · {en}", a, pair, [
                        txt([0.07, 0.07, 0.5, 0.1], hm, SERIF[(i + v) % len(SERIF)], 0.06, INK, align="left"),
                        txt([0.07, 0.17, 0.6, 0.04], en, SANS[i % len(SANS)], 0.014, CHARCOAL, align="left", uppercase=True, letterSpacingPct=45),
                        txt([0.6, 0.09, 0.33, 0.05], c, font, 0.018, GREY, align="right", letterSpacingPct=15),
                        txt([0.6, 0.88, 0.33, 0.04], f"{v + 2:02d} / 10", SANS[i % len(SANS)], 0.012, GREY, align="right", letterSpacingPct=30),
                        brand([0.07, 0.93, 0.6, 0.03], 0.0105, i + v, align="left", line=SHORT_BRAND[v])],
                        [deco("reportage-03", fit_rect("reportage-03", 0.07, 0.225, 0.3, a), LIGHT)], ["2 ảnh", "carousel"])
            # vertical story timeline (9:16) and 4:5 two-moment timeline
            for a, picks in ((0.5625, (1, 7, 14)), (0.8, (6, 14))):
                k = len(picks)
                cells = grid(k, 1, a, 0, 0.02, [0.3, 0.1, 0.62, 0.8])
                texts = [txt([0.06, c[1], 0.2, 0.04], M[p][0], STAMP[0], 0.016, STAMP_ORANGE, align="left") for c, p in zip(cells, picks)]
                texts += [txt([0.06, c[1] + 0.04, 0.22, 0.04], M[p][1], SANS[0], 0.011, GREY, align="left", letterSpacingPct=20) for c, p in zip(cells, picks)]
                texts += [txt([0.06, 0.03, 0.88, 0.05], "{{bride}} & {{groom}}  ·  {{date}}", SERIF[1], 0.022, INK, align="left"),
                          brand([0.06, 0.94, 0.88, 0.025], 0.01, k)]
                emit_p("social", "Story dòng thời gian", a, cells, texts,
                       [deco("reportage-04", fit_rect("reportage-04", 0.025, 0.1, 0.02, a), LIGHT)], [f"{k} ảnh", "dòng thời gian", "story"])

    # ===================== album spreads
    for key, (pw, ph) in ALBUM_PAGES.items():
        sa = 2 * pw / ph
        mm = lambda v, pw=pw: v / (2 * pw)
        mmy = lambda v, ph=ph: v / ph
        safe_x, fold = mm(15), mm(25)
        text_w = 0.5 - safe_x - fold
        sz = key.replace('-p', ' dọc').replace('-l', ' ngang')

        def spread(name, frames, texts, decos=(), tags=()):
            emit({"id": rid("album"), "kind": "album", "name": f"{name} ({sz})", "aspect": round(sa, 4), "spread": True,
                  "tags": [key] + T + list(tags), "slots": slots(frames, sa), "texts": list(texts), "decorations": list(decos)})

        # chapter opener: words on the left page, photo on the right page
        for ci, k in enumerate((1, 13)):
            hm, en, zh, ko = M[k]
            c, font = cjk(ci, zh, ko)
            spread(f"Mở chương · {en}", [[0.5, 0, 0.5, 1]], [
                txt([safe_x + mm(10), 0.36, text_w - mm(10), 0.04], f"CHAPTER {ci + 1:02d}", SANS[0], 0.014, GREY, align="left", letterSpacingPct=60),
                txt([safe_x + mm(10), 0.41, text_w - mm(10), 0.1], en, SERIF[ci % len(SERIF)], 0.05, INK, align="left"),
                txt([safe_x + mm(10), 0.53, text_w - mm(10), 0.04], c, font, 0.02, GREY, align="left", letterSpacingPct=15),
                txt([safe_x + mm(10), 0.6, text_w - mm(10), 0.04], "{{date}}  ·  " + hm, STAMP[0], 0.016, STAMP_ORANGE, align="left")],
                [deco("line-01", [safe_x + mm(10), 0.575, 0.05, 0.004], LIGHT)], ["chương", "1 ảnh"])
        # four-frame sequence, two per page, nothing on the fold
        cells = grid(1, 2, sa, 0, 0.01, [mm(20), 0.22, 0.5 - mm(45), 0.52]) + grid(1, 2, sa, 0, 0.01, [0.5 + mm(25), 0.22, 0.5 - mm(45), 0.52])
        texts = [txt([c[0], c[1] + c[3] + 0.02, c[2], 0.04], f"19:{15 + j:02d}", STAMP[0], 0.016, GREY, align="left") for j, c in enumerate(cells)]
        texts.append(txt([mm(20), 0.08, text_w, 0.06], "First Dance", SERIF[2], 0.04, INK, align="left"))
        tl_w = 0.5 - mm(45)
        spread("Chuỗi 4 khoảnh khắc", cells, texts, [deco("reportage-03", [0.5 + mm(25), 0.86, tl_w, tl_w * sa / 20], LIGHT)], ["4 ảnh", "chuỗi"])
        # six moments through the day, three per page
        left = grid(3, 1, sa, 0, 0.012, [mm(20), mmy(20), 0.5 - mm(45), 1 - mmy(40)])
        right = grid(3, 1, sa, 0, 0.012, [0.5 + mm(25), mmy(20), 0.5 - mm(45), 1 - mmy(40)])
        texts = []
        for c, k in zip(left + right, (1, 4, 6, 7, 14, 17)):
            texts.append(txt([c[0] + c[2] * 0.62, c[1] + c[3] * 0.84, c[2] * 0.36, c[3] * 0.12], M[k][0], STAMP[0], 0.014, WHITE, align="right"))
        spread("Một ngày qua 6 khoảnh khắc", left + right, texts, tags=["6 ảnh", "dòng thời gian"])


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
               bg=WHITE_BG,
               texts=[txt([safe_x, 0.22, text_w, 0.32], "{{bride}}\n&\n{{groom}}", SERIF[0], 0.1, INK, lineHeight=1.1),
                      txt([safe_x, 0.6, text_w, 0.06], "{{date}}", SANS[0], 0.022, TAUPE, uppercase=True, letterSpacingPct=40),
                      txt([safe_x, 0.67, text_w, 0.05], "{{venue}}", SERIF[1], 0.022, TAUPE),
                      brand([safe_x, 0.9, text_w, 0.03], 0.011, 0)],
               decos=[deco("line-05", [0.13, 0.55, 0.24, 0.04], GOLD)])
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
               bg=WHITE_BG,
               texts=[txt([0.5 + fold, 0.38, text_w, 0.14], "Thank You", SERIF[2], 0.12, INK),
                      txt([0.5 + fold, 0.54, text_w, 0.06], "{{bride}} & {{groom}}", SERIF[0], 0.026, TAUPE, uppercase=True, letterSpacingPct=25),
                      brand([0.5 + fold, 0.9, text_w, 0.03], 0.011, 1)])
        # gallery spread: quiet left page with caption, photo with wide margin on the right
        spread("Trang triển lãm", [page_inset(R, 45)], tags=["tối giản", "1 ảnh"], bg=WHITE_BG,
               texts=[txt([safe_x + mm(20), 0.62, text_w - mm(20), 0.06], PHRASES["en_photo"][2], SERIF[2], 0.03, INK, align="left"),
                      txt([safe_x + mm(20), 0.69, text_w - mm(20), 0.04], PHRASES["ko_mood"][0][0], KR[0], 0.018, GREY, align="left", letterSpacingPct=12),
                      txt([safe_x + mm(20), 0.75, text_w - mm(20), 0.03], "{{date}}  ·  {{venue}}", SANS[1], 0.012, GREY, align="left", letterSpacingPct=30),
                      brand([safe_x + mm(20), 0.9, text_w - mm(20), 0.03], 0.01, 2, align="left")])
        # 8. mosaic spreads
        for count in (3, 4, 5):
            left = split(page_inset(L), (count + 1) // 2, sa, gut)
            right = split(page_inset(R), count // 2 + (1 if count == 3 else 0) if count == 3 else count // 2, sa, gut)
            spread(f"Ghép tự do {len(left) + len(right)} ảnh", left + right, tags=[f"{len(left) + len(right)} ảnh"])
        # 9. half bleed + text
        spread("Nửa tràn + chữ", [L, page_inset([0.5, 0, 0.5, 0.7], 20)], tags=["2 ảnh"],
               texts=[txt([0.5 + fold, 0.74, text_w, 0.1], PHRASES["en"][1], SERIF[3], 0.05, INK)])
        # 9b. hero right + stack left (mirror)
        for k in (2, 3):
            left = grid(k, 1, sa, 0, gut, page_inset(L))
            spread(f"{k} ảnh + ảnh lớn", left + [R], tags=[f"{k + 1} ảnh"])
        # 9c. staggered three
        spread("Ba ảnh so le", [page_inset([0, 0, 0.5, 0.62], 18), page_inset([0.5, 0.0, 0.25, 0.55], 12),
                                page_inset([0.5, 0.45, 0.5, 0.55], 18)], tags=["3 ảnh"], bg=WHITE_BG)
        # 10. two-page portraits
        spread("Hai ảnh dọc", [page_inset(L, 30), page_inset(R, 30)], tags=["2 ảnh"], bg=WHITE_BG)
        # single pages
        single("Một ảnh tràn trang", [[0, 0, 1, 1]], tags=["1 ảnh"])
        single("Một ảnh có lề", [inset([0, 0, 1, 1], pa, 0.08)], tags=["1 ảnh"], bg=WHITE_BG)
        single("Hai ảnh", grid(2, 1, pa, 0.06, 0.02) if pa < 1 else grid(1, 2, pa, 0.06, 0.02), tags=["2 ảnh"])
        single("Bốn ảnh", grid(2, 2, pa, 0.06, 0.02), tags=["4 ảnh"])
        single("Trang chữ", [], tags=["chữ", "intro"], bg=WHITE_BG,
               texts=[txt([0.1, 0.35, 0.8, 0.18], "{{bride}} & {{groom}}", SERIF[1], 0.07, INK),
                      txt([0.1, 0.55, 0.8, 0.06], "{{date}}", SANS[2], 0.022, TAUPE, uppercase=True, letterSpacingPct=40),
                      brand([0.1, 0.9, 0.8, 0.03], 0.011, 3)],
               decos=[deco("line-01", [0.25, 0.27, 0.5, 0.06], SAGE)])
        single("Ảnh + chữ", [inset([0, 0, 1, 0.75], pa, 0.07)], tags=["1 ảnh"],
               texts=[txt([0.1, 0.78, 0.8, 0.12], PHRASES["en"][5], SERIF[4], 0.05, INK)])


def main():
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    text_templates()
    collage_templates()
    social_templates()
    poster_templates()
    minimal_photo_templates()
    album_templates()
    reportage_templates()
    print(counts, sum(counts.values()))


main()
