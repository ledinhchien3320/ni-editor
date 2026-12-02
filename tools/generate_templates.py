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
    """Text decor for photos, rebuilt Dec 2026 after the studio tried v0.1: styles of Korean, Chinese and Vietnamese
    wedding studios (Xiaohongshu / Pinterest / Instagram), own wording, no couple names or dates, studio = NAMITALY,
    big brand text = GLOW HOUSE. Every line is its own part (the parts are grouped when inserted)."""
    n = 0

    def tid():
        nonlocal n
        n += 1
        return f"text-{n:03d}"

    def emit_text(name, aspect, texts, decorations=(), style="", tags=()):
        emit({"id": tid(), "kind": "text", "name": name, "aspect": aspect, "tags": [style] + list(tags), "texts": texts,
              "decorations": list(decorations)})

    THIN = pick(["WindSong", "Ephesis", "Ms Madi", "The Nautigal", "Hurricane", "Corinthia"])
    ROMAN = pick(["Great Vibes", "Allura", "Alex Brush", "Pinyon Script", "Imperial Script", "Birthstone", "Meow Script", "Dancing Script"])
    DIDOT = pick(["Playfair Display", "Libre Bodoni", "Prata", "Cormorant Garamond", "Cormorant", "EB Garamond", "Fraunces", "Lora"])
    CAPS = pick(["Montserrat", "Josefin Sans", "Be Vietnam Pro", "Raleway", "Urbanist", "Questrial"])
    BIG = pick(["Oswald", "Big Shoulders Display"])

    def col(i):  # most decor sits on photos: white first, then ink for light backgrounds
        return INK if i % 3 == 2 else WHITE

    NAMI = ["NAMITALY STUDIO", "PHOTOGRAPHY BY NAMITALY", "NAMITALY  ·  WEDDING SNAP", "A LOVE STORY BY NAMITALY",
            "NAMITALY BRIDAL", "NAMITALY  ·  PRE-WEDDING", "MADE WITH LOVE AT NAMITALY", "NAMITALY  ·  COLLECTION 07"]
    KO_SCRIPT = ["our moment", "you & me", "always us", "sweet days", "with love", "my favorite person", "a little forever",
                 "hold my hand", "softly yours", "just us two", "today & always", "in your arms"]
    KO_LINE = ["우리의 봄날", "너와 나", "오늘부터 우리", "영원히 함께", "설레는 하루", "너의 곁에서", "함께라서 행복해", "소중한 순간",
               "우리의 이야기", "반짝이는 날", "늘 지금처럼", "첫눈처럼 너에게"]
    ZH_LINE = ["我们的婚纱照", "余生请多指教", "一生一世", "爱你如初", "遇见你很幸运", "执子之手 与子偕老", "白首不分离", "甜蜜时光",
               "往后余生 都是你", "岁月静好", "我们结婚啦", "幸福的模样"]
    ZH_SHORT = ["一生一世", "爱你如初", "甜蜜时光", "岁月静好", "白首不分离", "幸福的模样", "执子之手", "我们结婚啦"]

    # ---------------------------------------------------------------- Hàn Quốc: thin handwriting, airy, Korean line
    for i in range(12):
        emit_text(KO_SCRIPT[i] + " · 한", 2.6, [
            txt([0.04, 0.0, 0.92, 0.6], KO_SCRIPT[i], THIN[i % len(THIN)], 0.42, col(i)),
            txt([0.1, 0.62, 0.8, 0.16], KO_LINE[i], KR[i % len(KR)], 0.1, col(i), letterSpacingPct=10),
            txt([0.1, 0.82, 0.8, 0.12], NAMI[i % len(NAMI)], CAPS[i % len(CAPS)], 0.06, col(i), letterSpacingPct=60)], style="Hàn Quốc")
    for i in range(10):
        emit_text(KO_LINE[(i + 3) % 12] + " (trái)", 2.0, [
            txt([0.04, 0.06, 0.9, 0.2], KO_LINE[(i + 3) % 12], KR[(i + 1) % len(KR)], 0.13, col(i), align="left", letterSpacingPct=8),
            txt([0.02, 0.24, 0.96, 0.52], KO_SCRIPT[(i + 5) % 12], THIN[(i + 2) % len(THIN)], 0.36, col(i), align="left"),
            txt([0.04, 0.8, 0.9, 0.1], ["WEDDING SNAP  —  NAMITALY", "NAMITALY STUDIO", "GLOW HOUSE  ·  NAMITALY"][i % 3],
                CAPS[(i + 2) % len(CAPS)], 0.055, col(i), align="left", letterSpacingPct=55)], style="Hàn Quốc")
    for i in range(10):
        emit_text(KO_LINE[(i + 6) % 12] + " (chữ Hàn lớn)", 3.2, [
            txt([0, 0.02, 1, 0.46], KO_LINE[(i + 6) % 12], KR[i % len(KR)], 0.32, col(i), letterSpacingPct=6),
            txt([0.1, 0.46, 0.8, 0.36], KO_SCRIPT[(i + 1) % 12], THIN[(i + 3) % len(THIN)], 0.27, col(i)),
            txt([0.2, 0.84, 0.6, 0.12], "NAMITALY  ·  GLOW HOUSE", CAPS[i % len(CAPS)], 0.07, col(i), letterSpacingPct=60)], style="Hàn Quốc")
    for i in range(8):
        emit_text("Poster Hàn · " + KO_SCRIPT[(i + 7) % 12], 1.6, [
            txt([0.1, 0.03, 0.8, 0.08], "A WEDDING SNAP BY NAMITALY", CAPS[(i + 1) % len(CAPS)], 0.04, col(i), letterSpacingPct=60),
            txt([0.02, 0.15, 0.96, 0.5], KO_SCRIPT[(i + 7) % 12], THIN[(i + 4) % len(THIN)], 0.34, col(i)),
            txt([0.1, 0.68, 0.8, 0.1], KO_LINE[(i + 9) % 12], KR[(i + 2) % len(KR)], 0.065, col(i), letterSpacingPct=12),
            txt([0.1, 0.84, 0.8, 0.08], ["SPRING  ·  SUMMER  ·  AUTUMN  ·  WINTER", "GLOW HOUSE SEASON", "SEOUL MOOD  ·  GLOW HOUSE",
                                         "SHOT AT GLOW HOUSE"][i % 4], CAPS[(i + 3) % len(CAPS)], 0.04, col(i), letterSpacingPct=50)],
            style="Hàn Quốc", tags=["poster"])

    # ---------------------------------------------------------------- Trung Quốc: serif caps titles, Chinese lines, layering
    C_TITLES = ["LOVE STORY", "FOREVER", "OUR WEDDING", "TRUE LOVE", "GLOW HOUSE", "TOGETHER", "MY LOVE", "GLOW HOUSE",
                "SWEET HEART", "THE ONE", "GLOW HOUSE", "LOVE DIARY"]
    for i in range(12):
        emit_text(C_TITLES[i] + " · 中", 2.4, [
            txt([0, 0.04, 1, 0.42], C_TITLES[i], DIDOT[i % len(DIDOT)], 0.32, col(i), uppercase=True, letterSpacingPct=16),
            txt([0.1, 0.5, 0.8, 0.18], ZH_LINE[i], ZH[i % len(ZH)], 0.12, col(i), letterSpacingPct=30),
            txt([0.1, 0.74, 0.8, 0.12], NAMI[(i + 1) % len(NAMI)], CAPS[i % len(CAPS)], 0.06, col(i), letterSpacingPct=50)],
            style="Trung Quốc")
    C_BOLD = ["FOREVER", "AMOUR", "SWEET", "LOVE", "BLISS", "DESTINY", "ROMANCE", "YOURS", "HONEY", "ALWAYS"]
    C_OVER = ["always", "with you", "my dear", "you & me", "so in love", "meant to be", "by your side", "only you", "sweet life", "for keeps"]
    for i in range(10):
        emit_text(C_BOLD[i] + " (chồng chữ)", 2.2, [
            txt([0, 0.06, 1, 0.56], C_BOLD[i], DIDOT[(i + 2) % len(DIDOT)], 0.46, "#B3FFFFFF" if i % 3 != 2 else "#B31E1E1E",
                uppercase=True, letterSpacingPct=8, styleName="Bold"),
            txt([0.1, 0.3, 0.8, 0.42], C_OVER[i], ROMAN[i % len(ROMAN)], 0.3, col(i)),
            txt([0.15, 0.78, 0.7, 0.14], ZH_SHORT[i % len(ZH_SHORT)], ZH[(i + 1) % len(ZH)], 0.08, col(i), letterSpacingPct=40)],
            style="Trung Quốc")
    V_EN = [("SAY YES", "to forever"), ("THE ONE", "it was you"), ("OUR DAY", "sweet & slow"), ("SO LUCKY", "to find you"),
            ("HOME", "is you"), ("WITH YOU", "every day"), ("FOREVER", "and a day"), ("MY HEART", "says yes")]
    for i in range(8):
        zh = ZH_SHORT[i].replace(" ", "")[:6]
        a, b = V_EN[i]
        emit_text(zh + " (dọc)", 1.3, [
            txt([0.04, 0.05, 0.16, 0.9], "\n".join(zh), ZH[i % len(ZH)], 0.085, col(i), lineHeight=1.15),
            txt([0.26, 0.2, 0.7, 0.2], a, DIDOT[i % len(DIDOT)], 0.15, col(i), align="left", uppercase=True, letterSpacingPct=12),
            txt([0.26, 0.4, 0.7, 0.22], b, ROMAN[(i + 3) % len(ROMAN)], 0.16, col(i), align="left"),
            txt([0.26, 0.72, 0.7, 0.08], "NAMITALY STUDIO", CAPS[i % len(CAPS)], 0.045, col(i), align="left", letterSpacingPct=60)],
            style="Trung Quốc", tags=["dọc"])
    for i in range(10):
        emit_text(ZH_LINE[(i + 2) % 12] + " (bìa)", 2.0, [
            txt([0, 0.04, 1, 0.46], ZH_LINE[(i + 2) % 12], (ZH + ZH_BRUSH)[i % (len(ZH) + 1)], 0.3, col(i), letterSpacingPct=8),
            txt([0.1, 0.54, 0.8, 0.16], ["our wedding diary", "a love letter in photos", "the sweetest chapter", "two hearts, one story",
                                         "love, written in light"][i % 5], DIDOT[(i + 4) % len(DIDOT)], 0.1, col(i)),
            txt([0.3, 0.76, 0.4, 0.12], "NAMITALY", CAPS[(i + 1) % len(CAPS)], 0.06, col(i), letterSpacingPct=80)], style="Trung Quốc")

    # ---------------------------------------------------------------- Việt Nam: classic script titles, GLOW HOUSE mastheads
    V_SCRIPT = ["Happy Wedding", "Just Married", "Our Love Story", "Sweet Love", "Forever Love", "Love Story", "Wedding Day",
                "Be My Love", "The Big Day", "Love Forever"]
    for i in range(10):
        emit_text(V_SCRIPT[i], 2.5, [
            txt([0, 0.02, 1, 0.56], V_SCRIPT[i], ROMAN[i % len(ROMAN)], 0.4, col(i)),
            txt([0.1, 0.62, 0.8, 0.16], ["GLOW HOUSE", "NAMITALY STUDIO"][i % 2], DIDOT[i % len(DIDOT)], 0.1, col(i), letterSpacingPct=45),
            txt([0.1, 0.8, 0.8, 0.1], ["PRE-WEDDING COLLECTION", "WEDDING COLLECTION", "LOVE IN EVERY FRAME"][i % 3], CAPS[i % len(CAPS)], 0.055,
                col(i), letterSpacingPct=55)], style="Việt Nam")
    V_OVER = ["love story", "forever", "sweet day", "with love", "always", "our day", "true love", "in love", "my dear", "sweetheart",
              "honey", "for you"]
    for i in range(12):
        emit_text("GLOW HOUSE · " + V_OVER[i], 2.8, [
            txt([0, 0.06, 1, 0.5], "GLOW HOUSE", DIDOT[i % len(DIDOT)], 0.42, col(i), uppercase=True, letterSpacingPct=10),
            txt([0.18, 0.36, 0.64, 0.38], V_OVER[i], ROMAN[(i + 2) % len(ROMAN)], 0.3, col(i)),
            txt([0.1, 0.82, 0.8, 0.1], NAMI[(i + 2) % len(NAMI)], CAPS[(i + 1) % len(CAPS)], 0.055, col(i), letterSpacingPct=55)],
            style="Việt Nam")
    V_TOP = ["OUR", "THE", "MY", "A", "OUR", "THE", "SWEET", "OUR", "THE", "PURE"]
    V_MID = ["Love Story", "Wedding", "Forever", "Promise", "Little World", "Best Day", "Moments", "Happy Ever", "Honeymoon", "Romance"]
    for i in range(10):
        emit_text(V_TOP[i] + " " + V_MID[i], 2.2, [
            txt([0.2, 0.03, 0.6, 0.12], V_TOP[i], CAPS[i % len(CAPS)], 0.08, col(i), letterSpacingPct=90),
            txt([0, 0.16, 1, 0.56], V_MID[i], ROMAN[(i + 4) % len(ROMAN)], 0.38, col(i)),
            txt([0.1, 0.76, 0.8, 0.12], ["NAMITALY BRIDAL", "NAMITALY  ·  GLOW HOUSE"][i % 2], DIDOT[(i + 1) % len(DIDOT)], 0.065, col(i),
                letterSpacingPct=50)], style="Việt Nam")

    # ---------------------------------------------------------------- Tạp chí: magazine covers and film titles
    COVER = [("Love, in every frame", "SPRING BRIDES  ·  NAMITALY EDIT"), ("The art of slow love", "THE NAMITALY ISSUE"),
             ("Golden hour, golden us", "50 FRAMES OF FOREVER"), ("Yes, a thousand times", "INSIDE THE NAMITALY STUDIO"),
             ("Soft light, softer hearts", "THE BRIDE EDIT  ·  NAMITALY"), ("Made for each other", "NAMITALY  ·  COLLECTION 07"),
             ("A day to remember", "LOVE NOTES FROM NAMITALY"), ("Two hearts, one story", "THE WEDDING EDIT  ·  NAMITALY")]
    for i in range(8):
        big, small = COVER[i]
        mast = DIDOT[i % len(DIDOT)] if i % 2 == 0 else BIG[i % len(BIG)]
        emit_text("Bìa tạp chí GLOW HOUSE", 0.75, [
            txt([0, 0.02, 1, 0.18], "GLOW HOUSE", mast, 0.15, col(i), uppercase=True, letterSpacingPct=4),
            txt([0, 0.205, 1, 0.04], ["THE WEDDING ISSUE  ·  NO. 07", "BRIDAL ISSUE  ·  VOL. 26", "THE LOVE ISSUE"][i % 3],
                CAPS[i % len(CAPS)], 0.024, col(i), letterSpacingPct=60),
            txt([0.04, 0.66, 0.62, 0.08], big, ROMAN[i % len(ROMAN)], 0.058, col(i), align="left"),
            txt([0.04, 0.755, 0.62, 0.04], small, CAPS[(i + 1) % len(CAPS)], 0.022, col(i), align="left", letterSpacingPct=40),
            txt([0.44, 0.92, 0.52, 0.04], "PHOTOGRAPHED AT GLOW HOUSE", CAPS[(i + 2) % len(CAPS)], 0.018, col(i), align="right",
                letterSpacingPct=40)], style="Tạp chí", tags=["poster"])
    E_TITLES = ["THE ONE", "DESTINY", "AMOUR", "ETERNAL", "ROMANCE", "SAY YES", "TOGETHER", "TRUE LOVE", "SERENDIPITY", "EVER AFTER"]
    E_SUB = [("우리의 이야기", KR), ("命中注定", ZH), ("사랑해", KR), ("一生一世", ZH), ("설레는 하루", KR), ("我们结婚啦", ZH),
             ("너와 나", KR), ("爱你如初", ZH), ("반짝이는 날", KR), ("白首不分离", ZH)]
    for i in range(10):
        sub, fonts = E_SUB[i]
        emit_text(E_TITLES[i] + " (poster phim)", 2.2, [
            txt([0.05, 0.03, 0.9, 0.08], "A NAMITALY FILM", CAPS[i % len(CAPS)], 0.05, col(i), letterSpacingPct=70),
            txt([0, 0.15, 1, 0.45], E_TITLES[i], DIDOT[(i + 3) % len(DIDOT)], 0.32, col(i), uppercase=True, letterSpacingPct=14),
            txt([0.1, 0.62, 0.8, 0.13], sub, fonts[i % len(fonts)], 0.08, col(i), letterSpacingPct=25),
            txt([0.05, 0.8, 0.9, 0.12], "STARRING THE BRIDE AND THE GROOM  ·  SHOT AT GLOW HOUSE  ·  A STORY OF TWO", BIG[i % len(BIG)],
                0.042, col(i), letterSpacingPct=12)], style="Tạp chí", tags=["poster"])

    # ---------------------------------------------------------------- Viết tay: Pinterest-style script quotes
    S_PHRASES = ["my favorite chapter", "softly, slowly, us", "a quiet kind of forever", "you, always you", "the start of us",
                 "love looks good on us", "here's to us", "our sweetest season", "golden hour, golden us", "hand in hand",
                 "everyday love", "still falling for you"]
    for i in range(12):
        emit_text(S_PHRASES[i], 2.4, [
            txt([0.02, 0.02, 0.96, 0.64], S_PHRASES[i], (ROMAN if i % 2 == 0 else THIN)[i % 6], 0.34, col(i)),
            txt([0.1, 0.72, 0.8, 0.14], ["— with love, Namitaly", "Namitaly  ·  Glow House", "captured by Namitaly"][i % 3],
                DIDOT[i % len(DIDOT)], 0.08, col(i), letterSpacingPct=8)], style="Viết tay")
    S_TWO = [("the", "honeymoon"), ("our", "forever"), ("pure", "magic"), ("so", "in love"), ("the", "big yes"), ("our", "happy place"),
             ("just", "married"), ("sweet", "promise")]
    for i in range(8):
        a, b = S_TWO[i]
        emit_text(a + " " + b, 2.0, [
            txt([0.04, 0.02, 0.5, 0.3], a, THIN[i % len(THIN)], 0.22, col(i), align="left"),
            txt([0.08, 0.24, 0.9, 0.52], b, ROMAN[(i + 1) % len(ROMAN)], 0.38, col(i)),
            txt([0.3, 0.8, 0.66, 0.1], "GLOW HOUSE  ·  NAMITALY", CAPS[i % len(CAPS)], 0.05, col(i), align="right", letterSpacingPct=55)],
            style="Viết tay")

    # ---------------------------------------------------------------- Tối giản: spaced caps, hairlines, signatures
    for i in range(8):
        emit_text("GLOW HOUSE giãn chữ", 5.0, [
            txt([0, 0.04, 1, 0.46], "GLOW HOUSE", (CAPS if i % 2 == 0 else DIDOT)[i % 6], 0.34, col(i), letterSpacingPct=60),
            txt([0.2, 0.66, 0.6, 0.26], ["namitaly studio", "by namitaly", "wedding snap", "namitaly  ·  since day one"][i % 4],
                DIDOT[(i + 1) % len(DIDOT)], 0.16, col(i), letterSpacingPct=20)],
            [deco("line-01", [0.44, 0.57, 0.12, 0.02], col(i))], style="Tối giản")
    for i in range(8):
        emit_text("Chữ ký Namitaly", 4.0, [
            txt([0, 0.02, 1, 0.62], "Namitaly", THIN[i % len(THIN)], 0.46, col(i)),
            txt([0.1, 0.7, 0.8, 0.2], ["WEDDING SNAP  ·  GLOW HOUSE", "PHOTOGRAPHY", "BRIDAL STUDIO", "GLOW HOUSE"][i % 4],
                CAPS[(i + 2) % len(CAPS)], 0.1, col(i), letterSpacingPct=70)], style="Tối giản")
    for i in range(6):
        emit_text("N° · wedding snap", 3.0, [
            txt([0, 0.04, 0.3, 0.4], f"N°{i + 1:02d}", DIDOT[(i + 2) % len(DIDOT)], 0.3, col(i), align="left"),
            txt([0.32, 0.1, 0.68, 0.3], ["wedding snap", "the first look", "golden hour", "after the vows", "a quiet moment", "last dance"][i],
                DIDOT[i % len(DIDOT)], 0.2, col(i), align="left"),
            txt([0.32, 0.56, 0.68, 0.14], "NAMITALY  ·  GLOW HOUSE", CAPS[i % len(CAPS)], 0.08, col(i), align="left", letterSpacingPct=60)],
            [deco("line-01", [0.32, 0.48, 0.3, 0.012], col(i))], style="Tối giản")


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

    def lit(x):
        # Text decor carries no couple names or dates any more: fixed, editable words instead.
        t = x["text"]
        for k, v in (("{{bride}} & {{groom}}", "Our Wedding Day"), ("{{date}}  ·  ", "WEDDING DAY  ·  "), ("{{date}}  ", "WEDDING DAY  "),
                     ("{{date}}", "WEDDING DAY"), ("{{studio}}", "NAMITALY"), ("{{set}}", "GLOW HOUSE")):
            t = t.replace(k, v)
        return dict(x, text=t)

    def emit_t(name, aspect, texts, decos=(), tags=()):
        emit({"id": rid("text"), "kind": "text", "name": name, "aspect": aspect, "tags": T + ["Phóng sự"] + list(tags),
              "texts": [lit(x) for x in texts], "decorations": list(decos)})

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
        rows = [txt([0.2, 0.2 + k * 0.5 / 6, 0.74, 0.5 / 6], f"{hm}     {en}", SANS[(i + 1) % len(SANS)], 0.03, CHARCOAL, align="left")
                for k, (hm, en, _, _) in enumerate(picks)]
        emit_t("Dòng thời gian cả ngày", a, [
            txt([0.12, 0.04, 0.8, 0.08], ["The Day", "Our Day", "Timeline", "Hour by Hour"][i], SERIF[i % len(SERIF)], 0.06, INK, align="left"),
            txt([0.12, 0.13, 0.8, 0.04], "{{date}}", SANS[i % len(SANS)], 0.018, GREY, align="left", letterSpacingPct=40)] + rows + [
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
ALBUM_PAGES = {"25x30-p": (250, 300), "25x30-l": (300, 250), "30x40-p": (300, 400), "30x40-l": (400, 300),
               "25x35-p": (250, 350), "25x35-l": (350, 250)}  # 25×35 added Dec 2026 (most VN labs print it)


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

# --------------------------------------------------------------------------- Dec 2026: fanpage / Tizino-style update
def fanpage_templates():
    """Added after studying Vietnamese wedding-reportage fanpages and the Tizino album / typo sets (album 25×35, reportage,
    tall 'truyền thông' posts, typo per ceremony, album covers). Wording stays English with CJK accents (studio rule),
    everything sits on white, and every layout is an original recipe."""
    n = {}

    def nid(kind):
        n[kind] = n.get(kind, 0) + 1
        return f"{kind}-fp-{n[kind]:03d}"

    THIN = pick(["WindSong", "Ephesis", "Ms Madi", "The Nautigal", "Hurricane", "Corinthia"])
    ROMAN = pick(["Great Vibes", "Allura", "Alex Brush", "Pinyon Script", "Imperial Script", "Birthstone", "Dancing Script"])
    DIDOT = pick(["Playfair Display", "Libre Bodoni", "Prata", "Cormorant Garamond", "EB Garamond", "Fraunces", "Lora"])
    CAPS = pick(["Montserrat", "Josefin Sans", "Be Vietnam Pro", "Raleway", "Urbanist", "Questrial"])
    BIG = pick(["Oswald", "Big Shoulders Display"])
    M = PHRASES["reportage_moments"]

    def col(i):
        return INK if i % 3 == 2 else WHITE

    # ceremony, small caps line, CJK accent (font) — Vietnamese wedding-day ceremonies, worded in English
    CER = [("Tea Ceremony", "THE TEA CEREMONY", "奉茶", ZH), ("The Engagement", "ENGAGEMENT DAY", "약혼식", KR),
           ("Welcoming the Bride", "WELCOMING THE BRIDE", "迎亲", ZH), ("Family Blessing", "FAMILY BLESSING", "가족의 축복", KR),
           ("Wedding Ceremony", "THE WEDDING CEREMONY", "婚礼", ZH), ("The Reception", "WEDDING RECEPTION", "웨딩 파티", KR),
           ("The Farewell", "THE BRIDE'S FAREWELL", "出嫁", ZH), ("Our Vows", "THE WEDDING CEREMONY", "본식", KR),
           ("Just Married", "WEDDING RECEPTION", "新婚", ZH), ("Happy Wedding", "THE TEA CEREMONY", "결혼식", KR)]
    XI = "囍"
    XI_FONT = "Noto Serif SC"  # the one bundled CJK face that has 囍

    def emit_text(name, aspect, texts, decos=(), style="", tags=()):
        emit({"id": nid("text"), "kind": "text", "name": name, "aspect": aspect, "tags": [style] + list(tags), "texts": texts,
              "decorations": list(decos)})

    # ================================================================ text: Nghi lễ (ceremony typo)
    for i, (title, caps, cjk, cfont) in enumerate(CER):  # N1 script title, caps line, signature; 囍 crown on every other one
        top = 0.0
        texts = []
        if i % 2 == 0:
            texts.append(txt([0.4, 0.0, 0.2, 0.2], XI, XI_FONT, 0.17, col(i)))
            top = 0.2
        texts += [txt([0.02, top, 0.96, 0.5 - top * 0.4], title, ROMAN[i % len(ROMAN)], 0.36 - top * 0.5, col(i)),
                  txt([0.1, 0.64, 0.8, 0.12], caps, CAPS[i % len(CAPS)], 0.075, col(i), letterSpacingPct=55),
                  txt([0.2, 0.82, 0.6, 0.1], "NAMITALY STUDIO", DIDOT[i % len(DIDOT)], 0.06, col(i), letterSpacingPct=40)]
        emit_text(title + (" · 囍" if i % 2 == 0 else ""), 2.4, texts, style="Nghi lễ", tags=["lễ cưới"])
    OVER = ["with love", "forever", "two families", "one promise", "blessed", "together", "always", "today", "our day", "for life"]
    for i, (title, caps, cjk, cfont) in enumerate(CER):  # N2 spaced caps ceremony + script overlay + CJK + brand
        use_xi = i in (2, 7)
        accent, afont = (XI, [XI_FONT]) if use_xi else (cjk, cfont)
        emit_text(caps.title() + " (chữ lồng)", 3.0, [
            txt([0, 0.08, 1, 0.38], caps.replace("THE ", ""), DIDOT[(i + 2) % len(DIDOT)], 0.3, col(i), letterSpacingPct=18),
            txt([0.1, 0.32, 0.8, 0.42], OVER[i], THIN[i % len(THIN)], 0.34, col(i)),
            txt([0.3, 0.72, 0.4, 0.12], accent, afont[i % len(afont)], 0.1, col(i), letterSpacingPct=20),
            txt([0.15, 0.87, 0.7, 0.09], "NAMITALY  ·  GLOW HOUSE", CAPS[(i + 1) % len(CAPS)], 0.05, col(i), letterSpacingPct=60)],
            style="Nghi lễ", tags=["lễ cưới"])
    for i, (title, caps, cjk, cfont) in enumerate(CER[:8]):  # N3 in a hairline frame
        emit_text(title + " (khung)", 3.33, [
            txt([0.1, 0.16, 0.8, 0.42], title, DIDOT[i % len(DIDOT)], 0.34, col(i)),
            txt([0.15, 0.6, 0.7, 0.12], caps, CAPS[(i + 2) % len(CAPS)], 0.08, col(i), letterSpacingPct=50),
            txt([0.3, 0.74, 0.4, 0.1], "NAMITALY", CAPS[i % len(CAPS)], 0.06, col(i), letterSpacingPct=80)],
            [deco("frame-09" if i % 2 == 0 else "frame-11", [0.0, 0.0, 1.0, 1.0], col(i))], style="Nghi lễ", tags=["lễ cưới", "khung"])
    for i in range(6):  # N4 GLOW HOUSE masthead for the ceremony set
        title, caps, cjk, cfont = CER[(i * 3) % len(CER)]
        texts = [txt([0, 0.04, 1, 0.42], "GLOW HOUSE", DIDOT[(i + 1) % len(DIDOT)], 0.34, col(i), uppercase=True, letterSpacingPct=12),
                 txt([0.15, 0.34, 0.7, 0.34], title.lower(), ROMAN[(i + 3) % len(ROMAN)], 0.25, col(i)),
                 txt([0.1, 0.72, 0.8, 0.1], caps + "  ·  NAMITALY", CAPS[i % len(CAPS)], 0.06, col(i), letterSpacingPct=45)]
        if i % 3 == 0:
            texts.append(txt([0.44, 0.84, 0.12, 0.14], XI, XI_FONT, 0.12, col(i)))
        emit_text("GLOW HOUSE · " + title, 2.6, texts, style="Nghi lễ", tags=["lễ cưới"])

    # ================================================================ text: more Phóng sự (documentary)
    for i in range(12):  # R1 chapter card: number, moment, hour stamp, documentary line
        hm, en, zh, ko = M[(i * 3) % len(M)]
        emit_text(f"Chương {i + 1:02d} · {en}", 2.4, [
            txt([0.0, 0.0, 0.3, 0.62], f"{i + 1:02d}", DIDOT[i % len(DIDOT)], 0.5, col(i), align="left"),
            txt([0.3, 0.08, 0.7, 0.32], en, DIDOT[(i + 3) % len(DIDOT)], 0.22, col(i), align="left"),
            txt([0.3, 0.42, 0.7, 0.14], (zh if i % 2 == 0 else ko), (ZH if i % 2 == 0 else KR)[i % 2], 0.09, col(i), align="left", letterSpacingPct=15),
            txt([0.0, 0.72, 0.4, 0.12], "• " + hm, STAMP[0], 0.08, STAMP_ORANGE, align="left"),
            txt([0.4, 0.74, 0.6, 0.1], "A WEDDING DAY DOCUMENTARY  ·  NAMITALY", CAPS[i % len(CAPS)], 0.05, col(i), align="right", letterSpacingPct=35)],
            [deco("reportage-03", [0.0, 0.66, 1.0, 0.03], col(i))], style="Phóng sự", tags=["fanpage", "chương"])
    ROLL = ["the in-between moments", "nothing staged", "as it happened", "the quiet before", "unposed, unhurried",
            "real tears, real laughs", "every little thing", "the day in frames"]
    for i in range(8):  # R2 film roll label
        emit_text("Cuộn phim · " + ROLL[i], 3.0, [
            txt([0.0, 0.02, 0.6, 0.14], f"ROLL {i + 3:02d}  ·  FRAME {12 + i * 3:02d}A", STAMP[0], 0.09, STAMP_ORANGE, align="left"),
            txt([0.0, 0.2, 1.0, 0.5], ROLL[i], THIN[(i + 1) % len(THIN)], 0.36, col(i), align="left"),
            txt([0.0, 0.8, 0.7, 0.12], "NAMITALY  ·  GLOW HOUSE", CAPS[(i + 3) % len(CAPS)], 0.06, col(i), align="left", letterSpacingPct=60)],
            [deco("reportage-05", [0.0, 0.74, 0.62, 0.02], col(i))], style="Phóng sự", tags=["fanpage", "phim"])
    MAST = [("WEDDING DAY", "unposed  ·  unscripted  ·  unforgettable"), ("GLOW HOUSE", "a documentary of the day"),
            ("THE DAY", "from the first light to the last dance"), ("GLOW HOUSE", "the story, exactly as it was"),
            ("REAL LOVE", "candid frames by namitaly"), ("WEDDING FILM", "moments you were too busy to see")]
    for i, (big, sub) in enumerate(MAST):  # R3 condensed masthead
        emit_text(big.title() + " (phóng sự)", 2.8, [
            txt([0, 0.02, 1, 0.5], big, BIG[i % len(BIG)], 0.42, col(i), letterSpacingPct=8),
            txt([0.05, 0.56, 0.9, 0.14], sub, DIDOT[(i + 4) % len(DIDOT)], 0.1, col(i)),
            txt([0.1, 0.78, 0.8, 0.1], "NAMITALY DOCUMENTARY", CAPS[(i + 2) % len(CAPS)], 0.055, col(i), letterSpacingPct=70),
            txt([0.42, 0.9, 0.16, 0.08], "REC •", STAMP[0], 0.05, STAMP_ORANGE)], style="Phóng sự", tags=["fanpage"])

    # ================================================================ social: tall "truyền thông" posts and dense grids
    SOC = {"2:3": 2 / 3, "4:5": 0.8, "1:1": 1.0, "9:16": 0.5625}
    TT = ["truyền thông", "phóng sự"]

    def emit_s(kind, name, a, frames, texts=(), decos=(), tags=(), radius=0.0, frame_kw=None):
        sl = slots(frames, a, radius, **(frame_kw or {}))
        emit({"id": nid(kind), "kind": kind, "name": name, "aspect": a, "tags": list(tags) + [f"{len(frames)} ảnh"], "slots": sl,
              "texts": list(texts), "decorations": list(decos)})

    def typo_block(i, a, y, h, x0=0.08, x1=0.92, align="center"):
        """Ceremony title + caps line + small signature inside [x0, y, x1-x0, h] of the page."""
        title, caps, cjk, cfont = CER[i % len(CER)]
        w = x1 - x0
        return [txt([x0, y, w, h * 0.5], title, ROMAN[i % len(ROMAN)], h * 0.36, INK, align=align),
                txt([x0, y + h * 0.52, w, h * 0.18], caps, CAPS[i % len(CAPS)], h * 0.1, CHARCOAL, align=align, letterSpacingPct=50),
                txt([x0, y + h * 0.74, w, h * 0.16], cjk, cfont[i % len(cfont)], h * 0.09, GREY, align=align, letterSpacingPct=15)]

    for label, a in SOC.items():
        short = min(a, 1.0)
        reps = {"2:3": 6, "4:5": 6, "1:1": 3, "9:16": 3}[label]
        for v in range(reps):  # S1 cover post: photo with white mat, ceremony typo under it
            m = 0.05
            photo = [m * short / a, m * short, 1 - 2 * m * short / a, 0.72 if a < 0.9 else 0.66]
            y = photo[1] + photo[3] + 0.02
            h = 0.94 - y
            emit_s("social", f"{label} — bìa truyền thông", a, [photo],
                   typo_block(v + int(a * 7), a, y, h) + [brand([0.1, 0.955, 0.8, 0.025], 0.009, v)], tags=[label] + TT + ["bìa"])
    for label in ("2:3", "4:5"):
        a = SOC[label]
        for k in (3, 4):  # S2 hero + a row of small frames, thin white lines like fanpage posts
            for top in (True, False):
                gut = 0.008
                g = gut * min(a, 1) 
                hero_h = 0.6 if a < 0.7 else 0.56
                band = 0.12
                if top:
                    hero = [0, 0, 1, hero_h]
                    row = [0, hero_h + g, 1, 1 - hero_h - g - band]
                    ty = 1 - band
                else:
                    row = [0, band, 1, 1 - hero_h - g - band]
                    hero = [0, 1 - hero_h, 1, hero_h]
                    ty = 0.0
                cells = grid(1, k, a, 0, gut, row)
                i = k * 2 + (0 if top else 1)
                title, caps, cjk, cfont = CER[i % len(CER)]
                texts = [txt([0.06, ty + band * 0.12, 0.6, band * 0.5], title, ROMAN[i % len(ROMAN)], band * 0.32, INK, align="left"),
                         txt([0.06, ty + band * 0.62, 0.6, band * 0.24], caps, CAPS[i % len(CAPS)], band * 0.12, GREY, align="left", letterSpacingPct=45),
                         brand([0.6, ty + band * 0.4, 0.34, band * 0.24], 0.0085, i, align="right", line="{{studio}}")]
                emit_s("social", f"{label} — ảnh lớn + {k} ảnh nhỏ", a, [hero] + cells, texts, tags=[label] + TT)
        for rows, cols, extra in ((3, 2, ""), (4, 2, ""), (3, 3, ""), (5, 2, ""), (4, 3, "")):  # S3 dense documentary grids
            head = 0.1
            body = [0, head, 1, 1 - head - 0.04]
            cells = grid(rows, cols, a, 0.02, 0.008, body)
            cnt = rows * cols
            i = cnt + int(a * 10)
            emit_s("social", f"{label} — lưới phóng sự {cnt} ảnh", a, cells, [
                txt([0.05, 0.025, 0.55, 0.05], "The Wedding Day", DIDOT[i % len(DIDOT)], 0.035, INK, align="left"),
                txt([0.05, 0.068, 0.55, 0.022], f"{cnt} FRAMES  ·  NO POSING", CAPS[i % len(CAPS)], 0.011, GREY, align="left", letterSpacingPct=45),
                txt([0.6, 0.035, 0.35, 0.03], M[i % len(M)][0] + "  ·  " + M[(i + 9) % len(M)][0], STAMP[0], 0.014, STAMP_ORANGE, align="right"),
                brand([0.1, 0.965, 0.8, 0.022], 0.0085, i)], tags=[label] + TT + ["lưới"])
    for label in ("2:3", "9:16"):
        a = SOC[label]
        for v, pattern in enumerate(([2, 1, 2], [1, 2, 1], [3, 1, 3])):  # S4 three bands with a quiet line in the middle
            gut = 0.006
            ys = [0.0, 0.0, 0.0]
            hs = [0.36, 0.28, 0.36] if v != 1 else [0.3, 0.4, 0.3]
            frames, y = [], 0.0
            for r, (cnt, h) in enumerate(zip(pattern, hs)):
                h *= 0.955  # leave a white foot for the signature
                frames += grid(1, cnt, a, 0, gut, [0, y, 1, h - gut * min(a, 1)])
                y += h
            i = v + (3 if label == "9:16" else 0)
            title, caps, cjk, cfont = CER[(i + 4) % len(CER)]
            emit_s("social", f"{label} — ba dải ảnh", a, frames, [
                brand([0.1, 0.975, 0.8, 0.02], 0.008, i, line="{{studio}}  ·  {{set}}")], tags=[label] + TT + ["dải"])
        for v in range(2):  # S5 timeline: frames on one side, hour stamps on the other
            picks = (1, 4, 7, 12) if v == 0 else (6, 9, 14, 17)
            left = v == 1
            cells = grid(4, 1, a, 0, 0.012, [0.38 if not left else 0.06, 0.08, 0.56, 0.84])
            texts = [txt([0.06, 0.02, 0.88, 0.05], "From Morning to Night", DIDOT[v], 0.03, INK, align="left")]
            for c, p in zip(cells, picks):
                tx = 0.06 if not left else 0.66
                texts.append(txt([tx, c[1] + c[3] * 0.32, 0.28, 0.04], M[p][0], STAMP[0], 0.02, STAMP_ORANGE, align="left"))
                texts.append(txt([tx, c[1] + c[3] * 0.32 + 0.042, 0.3, 0.035], M[p][1], DIDOT[(v + 2) % len(DIDOT)], 0.016, INK, align="left"))
            texts.append(brand([0.06, 0.95, 0.88, 0.022], 0.0085, v + 2, align="left"))
            emit_s("social", f"{label} — dòng thời gian", a, cells, texts,
                   [deco("reportage-04", [0.33 if not left else 0.64, 0.08, 0.008, 0.84], LIGHT)], tags=[label] + TT + ["dòng thời gian"])
        for v, k in enumerate((4, 5)):  # S6 vertical film strip with frame numbers
            cells = grid(k, 1, a, 0, 0.014, [0.16, 0.06, 0.68, 0.86])
            texts = [txt([0.03, c[1] + c[3] / 2 - 0.02, 0.12, 0.04], f"{14 + j * 2:02d}A", STAMP[0], 0.018, GREY) for j, c in enumerate(cells)]
            texts.append(txt([0.85, 0.06, 0.13, 0.04], "ISO 400", STAMP[0], 0.016, STAMP_ORANGE))
            texts.append(brand([0.1, 0.94, 0.8, 0.022], 0.0085, v + 4))
            emit_s("social", f"{label} — dải phim dọc {k} ảnh", a, cells, texts, tags=[label] + TT + ["phim"])

    # ================================================================ collage: contact sheet, instax, bento, magazine
    for v, (rows, cols, a) in enumerate(((4, 3, 0.707), (5, 4, 0.707), (4, 3, 0.8), (3, 3, 1.0), (6, 4, 0.707), (4, 4, 1.0))):
        body = [0.06, 0.1, 0.88, 0.8]
        cells = grid(rows, cols, a, 0, 0.0, body)
        pad_y = 0.03 / rows * 4
        frames = [[c[0] + 0.006, c[1] + 0.004, c[2] - 0.012, c[3] - pad_y] for c in cells]
        texts = [txt([f[0], f[1] + f[3] + 0.002, f[2] * 0.5, pad_y * 0.7], f"{j + 1}A", STAMP[0], pad_y * 0.45, STAMP_ORANGE, align="left")
                 for j, f in enumerate(frames)]
        texts += [txt([0.06, 0.03, 0.5, 0.045], "CONTACT SHEET", CAPS[v % len(CAPS)], 0.022, INK, align="left", letterSpacingPct=60),
                  txt([0.5, 0.035, 0.44, 0.04], f"ROLL {v + 1:02d}  ·  GLOW HOUSE", STAMP[0], 0.014, GREY, align="right"),
                  brand([0.06, 0.93, 0.88, 0.025], 0.009, v, align="left")]
        emit_s("collage", f"Contact sheet {rows * cols} ảnh", a, frames, texts, tags=["contact sheet", "phóng sự", "phim"])
    for v, (rows, cols, a) in enumerate(((2, 2, 1.0), (3, 3, 1.0), (3, 2, 0.8), (2, 2, 0.8), (4, 3, 0.75), (2, 3, 1.25))):
        short = min(a, 1.0)
        cell_area = [0.08, 0.08, 0.84, 0.78]
        cells = grid(rows, cols, a, 0, 0.05, cell_area)
        frames, texts = [], []
        for j, c in enumerate(cells):  # square instax-style photo inside each cell, caption under it
            side = min(c[2] * a, c[3] * 0.8)
            w, h = side / a, side
            fx, fy = c[0] + (c[2] - w) / 2, c[1]
            frames.append([fx, fy, w, h])
            texts.append(txt([fx, fy + h + 0.008, w, min(0.05, c[3] - h)], ["our day", "the vows", "smile", "cheers", "us", "hello, love"][j % 6],
                             THIN[(v + j) % len(THIN)], min(0.035, (c[3] - h) * 0.7), CHARCOAL))
        texts.append(brand([0.1, 0.92, 0.8, 0.025], 0.01, v + 1))
        emit_s("collage", f"Instax {len(frames)} ảnh", a, frames, texts, tags=["instax", "phóng sự"],
               frame_kw={"border": 0.05, "borderColor": "#FFEDEDED"})
    BENTO = [((3, 3), [(0, 0, 2, 2), (0, 2, 1, 1), (1, 2, 1, 1), (2, 0, 1, 1), (2, 1, 1, 1), (2, 2, 1, 1)]),
             ((3, 3), [(0, 0, 1, 2), (0, 2, 2, 1), (1, 0, 2, 1), (1, 1, 1, 1), (2, 1, 1, 2)]),
             ((4, 3), [(0, 0, 2, 2), (0, 2, 1, 1), (1, 2, 1, 1), (2, 0, 2, 1), (2, 1, 1, 2), (3, 1, 1, 1), (3, 2, 1, 1)]),
             ((4, 4), [(0, 0, 2, 2), (0, 2, 1, 2), (1, 2, 1, 1), (1, 3, 1, 1), (2, 0, 1, 1), (2, 1, 1, 1), (2, 2, 2, 2), (3, 0, 1, 2)])]
    for v, ((R, C), spans) in enumerate(BENTO):
        for a in (1.0, 0.8):
            body = inset([0, 0, 1, 1], a, 0.04)
            gx, gy = 0.012 * min(a, 1) / a, 0.012 * min(a, 1)
            cw, ch = (body[2] - (C - 1) * gx) / C, (body[3] - (R - 1) * gy) / R
            frames = [[body[0] + c * (cw + gx), body[1] + r * (ch + gy), cs * cw + (cs - 1) * gx, rs * ch + (rs - 1) * gy] for r, c, rs, cs in spans]
            emit_s("collage", f"Bento {len(frames)} ảnh", a, frames, [brand([0.1, 0.968, 0.8, 0.022], 0.0095, v)], tags=["bento", "phóng sự"])
    for v, a in enumerate((0.707, 0.8, 0.707, 0.8)):  # magazine reportage
        hero = [0.06, 0.2, 0.52, 0.72]
        col3 = grid(3, 1, a, 0, 0.012, [0.61, 0.2, 0.33, 0.72])
        title, caps, cjk, cfont = CER[(v * 2 + 4) % len(CER)]
        emit_s("collage", "Tạp chí phóng sự", a, [hero] + col3, [
            txt([0.06, 0.04, 0.88, 0.09], "THE WEDDING DAY" if v % 2 == 0 else "GLOW HOUSE", DIDOT[v % len(DIDOT)], 0.06, INK, letterSpacingPct=8),
            txt([0.06, 0.135, 0.6, 0.03], caps + "  ·  " + M[(v * 5) % len(M)][0], CAPS[v % len(CAPS)], 0.012, GREY, align="left", letterSpacingPct=45),
            txt([0.66, 0.13, 0.28, 0.04], cjk, cfont[v % len(cfont)], 0.016, GREY, align="right", letterSpacingPct=15),
            brand([0.06, 0.94, 0.88, 0.022], 0.0095, v, align="right")],
            [deco("line-01", [0.06, 0.175, 0.88, 0.004], LIGHT)], tags=["tạp chí", "phóng sự"])

    # ================================================================ album: covers and reportage spreads, every size
    for key, (pw, ph) in ALBUM_PAGES.items():
        sa, pa = 2 * pw / ph, pw / ph
        mm = lambda v, pw=pw: v / (2 * pw)
        mmy = lambda v, ph=ph: v / ph
        fold = mm(25)
        safe = mm(15)
        text_w = 0.5 - safe - fold
        sz = key.replace('-p', ' dọc').replace('-l', ' ngang')
        L, R = [0, 0, 0.5, 1], [0.5, 0, 0.5, 1]

        def pin(box, m=15):
            return [box[0] + mm(m), box[1] + mmy(m), box[2] - 2 * mm(m), box[3] - 2 * mmy(m)]

        def spread(name, frames, texts=(), decos=(), tags=()):
            emit({"id": nid("album"), "kind": "album", "name": f"{name} ({sz})", "aspect": round(sa, 4), "spread": True,
                  "tags": [key, "phóng sự"] + list(tags), "slots": slots(frames, sa), "texts": list(texts), "decorations": list(decos)})

        def cover(name, frames, texts, decos=()):
            emit({"id": nid("album"), "kind": "album", "name": f"Bìa · {name} ({sz})", "aspect": round(pa, 4), "spread": False,
                  "tags": [key, "bìa"], "slots": slots(frames, pa), "texts": list(texts), "decorations": list(decos)})

        # covers (front, single page): full-bleed title, matted photo, text-only
        ps = min(pa, 1.0)
        cover("Ảnh tràn + GLOW HOUSE", [[0, 0, 1, 1]], [
            txt([0.08, 0.07, 0.84, 0.1], "GLOW HOUSE", DIDOT[0], 0.07, WHITE, letterSpacingPct=14),
            txt([0.08, 0.17, 0.84, 0.03], "WEDDING ALBUM", CAPS[0], 0.014, WHITE, letterSpacingPct=80),
            txt([0.08, 0.92, 0.84, 0.025], "NAMITALY STUDIO", CAPS[1], 0.011, WHITE, letterSpacingPct=70)])
        mat = inset([0, 0, 1, 0.74], pa, 0.09)
        cover("Ảnh có lề + tên album", [mat], [
            txt([0.1, 0.78, 0.8, 0.08], "Our Wedding", ROMAN[0], 0.055, INK),
            txt([0.1, 0.865, 0.8, 0.025], "NAMITALY STUDIO  ·  GLOW HOUSE", CAPS[2], 0.012, GREY, letterSpacingPct=60)],
            [deco("line-01", [0.42, 0.9, 0.16, 0.004], LIGHT)])
        cover("Chữ trên nền trắng", [], [
            txt([0.1, 0.36, 0.8, 0.08], "THE WEDDING", DIDOT[1], 0.05, INK, letterSpacingPct=30),
            txt([0.2, 0.43, 0.6, 0.1], "of us", THIN[0], 0.07, INK),
            txt([0.1, 0.58, 0.8, 0.025], "GLOW HOUSE  ·  NAMITALY", CAPS[3], 0.012, GREY, letterSpacingPct=60)],
            [deco("line-01", [0.45, 0.55, 0.1, 0.004], LIGHT)])
        # wraparound cover spread: quiet back on the left, front on the right
        spread("Bìa trải (sau + trước)", [pin([0.5, 0, 0.5, 0.82], 30)], [
            txt([0.5 + mm(30), 0.86, 0.5 - mm(60), 0.05], "GLOW HOUSE", DIDOT[2], 0.035, INK, letterSpacingPct=20),
            txt([0.5 + mm(30), 0.915, 0.5 - mm(60), 0.025], "WEDDING ALBUM  ·  NAMITALY", CAPS[0], 0.011, GREY, letterSpacingPct=60),
            txt([mm(40), 0.9, 0.5 - mm(80), 0.025], "NAMITALY STUDIO", CAPS[1], 0.01, GREY, letterSpacingPct=70)], tags=["bìa"])
        # chapter spread: ceremony title on the left page, 2×2 on the right
        for ci, c in enumerate((0, 4)):
            title, caps, cjk, cfont = CER[c]
            spread(f"Mở chương · {title}", [pin([0, 0.42, 0.5, 0.58], 18)] + grid(2, 2, sa, 0, 0.01, pin(R, 18)), [
                txt([safe + mm(10), 0.1, text_w - mm(10), 0.08], title, ROMAN[ci], 0.05, INK, align="left"),
                txt([safe + mm(10), 0.19, text_w - mm(10), 0.03], caps, CAPS[ci], 0.012, GREY, align="left", letterSpacingPct=50),
                txt([safe + mm(10), 0.24, text_w - mm(10), 0.03], cjk, cfont[ci % len(cfont)], 0.014, GREY, align="left", letterSpacingPct=15),
                txt([safe + mm(10), 0.3, text_w - mm(10), 0.03], M[(c * 2 + 3) % len(M)][0], STAMP[0], 0.013, STAMP_ORANGE, align="left")],
                [deco("line-01", [safe + mm(10), 0.285, 0.06, 0.003], LIGHT)], ["chương", "5 ảnh"])
        # dense documentary spreads: 5 + 5, 6 + 6, 4 + 4 small with stamps
        left5 = [pin([0, 0, 0.5, 0.55], 18)] + grid(1, 2, sa, 0, 0.01, [mm(18), 0.55 + mmy(4), 0.5 - mm(36), 0.45 - mmy(22)])
        left5 = [left5[0]] + grid(2, 2, sa, 0, 0.01, [mm(18), 0.55, 0.5 - mm(36), 0.45 - mmy(18)])
        right5 = grid(2, 2, sa, 0, 0.01, [0.5 + mm(18), mmy(18), 0.5 - mm(36), 0.45 - mmy(18)]) + [pin([0.5, 0.45, 0.5, 0.55], 18)]
        spread("Phóng sự 10 ảnh", left5 + right5, tags=["10 ảnh"])
        spread("Phóng sự 12 ảnh", grid(3, 2, sa, 0, 0.01, pin(L, 18)) + grid(3, 2, sa, 0, 0.01, pin(R, 18)), tags=["12 ảnh", "lưới"])
        strip_l = grid(1, 4, sa, 0, 0.008, [mm(18), 0.3, 0.5 - mm(36), 0.4])
        strip_r = grid(1, 4, sa, 0, 0.008, [0.5 + mm(18), 0.3, 0.5 - mm(36), 0.4])
        texts = [txt([c[0], c[1] + c[3] + 0.015, c[2], 0.03], M[(j * 2 + 1) % len(M)][0], STAMP[0], 0.012, GREY, align="left")
                 for j, c in enumerate(strip_l + strip_r)]
        texts.append(txt([mm(18), 0.17, text_w, 0.06], "As It Happened", DIDOT[3], 0.035, INK, align="left"))
        spread("Dải 8 khoảnh khắc", strip_l + strip_r, texts, [deco("reportage-03", [mm(18), 0.8, 0.5 - mm(36), 0.01], LIGHT)], ["8 ảnh", "dòng thời gian"])
        # bento spread: big photo left, bento 3×3 right
        bx = pin(R, 18)
        gx, gy = 0.006, 0.006 * sa
        cw, ch = (bx[2] - 2 * gx) / 3, (bx[3] - 2 * gy) / 3
        bento = [[bx[0] + c * (cw + gx), bx[1] + r * (ch + gy), cs * cw + (cs - 1) * gx, rs * ch + (rs - 1) * gy]
                 for r, c, rs, cs in BENTO[0][1]]
        spread("Ảnh lớn + bento", [pin(L, 18)] + bento, tags=["7 ảnh", "bento"])
        # quote page + matted photo
        title, caps, cjk, cfont = CER[2]
        spread("Trang chữ + ảnh", [pin(R, 40)], [
            txt([safe + mm(20), 0.42, text_w - mm(20), 0.08], "every little thing", THIN[2], 0.045, INK, align="left"),
            txt([safe + mm(20), 0.51, text_w - mm(20), 0.03], caps, CAPS[2], 0.012, GREY, align="left", letterSpacingPct=50),
            brand([safe + mm(20), 0.9, text_w - mm(20), 0.025], 0.01, 3, align="left")], tags=["1 ảnh", "tối giản"])
        # contact-sheet spread with frame numbers
        cl = grid(4, 3, sa, 0, 0.006, pin(L, 22))
        cr = grid(4, 3, sa, 0, 0.006, pin(R, 22))
        spread("Contact sheet 24 ảnh", cl + cr, [txt([mm(22), mmy(10), 0.3, 0.03], "CONTACT SHEET  ·  ROLL 07", STAMP[0], 0.012, GREY, align="left")],
               tags=["24 ảnh", "contact sheet"])
        # staggered pair + caption, small photo left bottom, full right
        spread("Lệch trang", [[mm(25), 0.55, 0.5 - mm(80), 0.45 - mmy(25)], R], [
            txt([mm(25), 0.42, text_w - mm(10), 0.05], M[11][1], DIDOT[4], 0.03, INK, align="left"),
            txt([mm(25), 0.48, text_w - mm(10), 0.03], M[11][0], STAMP[0], 0.013, STAMP_ORANGE, align="left")], tags=["2 ảnh"])
        # three verticals, none on the fold
        tl = [pin(L, 22)]
        tr = grid(1, 2, sa, 0, 0.01, pin(R, 22))
        spread("Ba ảnh dọc", tl + tr, tags=["3 ảnh"])

# --------------------------------------------------------------------------- Dec 2026: varied text compositions
def variety_text_templates():
    """The first library repeated one composition (big line, caps line, signature, centred) in different fonts. These
    16 compositions — vertical CJK columns, turned side lines, hollow letters, staircases, justified blocks, corner
    splits, tickets, hairline strips, tall banners, tilted script, faint big glyphs, two columns, quotes, letter
    grids, caption posts, hollow numerals — each come in 8 shapes and are spread over every style."""
    n = [0]

    def nid():
        n[0] += 1
        return f"text-lx-{n[0]:03d}"

    THIN = pick(["WindSong", "Ephesis", "Ms Madi", "The Nautigal", "Hurricane", "Corinthia"])
    ROMAN = pick(["Great Vibes", "Allura", "Alex Brush", "Pinyon Script", "Imperial Script", "Birthstone", "Dancing Script"])
    DIDOT = pick(["Playfair Display", "Libre Bodoni", "Prata", "Cormorant Garamond", "EB Garamond", "Fraunces", "Lora"])
    CAPS = pick(["Montserrat", "Josefin Sans", "Be Vietnam Pro", "Raleway", "Urbanist", "Questrial"])
    BIG = pick(["Oswald", "Big Shoulders Display"])
    GEO = pick(["Montserrat", "Unbounded", "Space Grotesk", "Archivo"])
    ZHF, KRF = "Noto Serif SC", "Noto Serif KR"
    STYLES = ["Hàn Quốc", "Trung Quốc", "Việt Nam", "Tạp chí", "Viết tay", "Tối giản", "Phóng sự", "Nghi lễ"]
    CAPS_LINES = ["NAMITALY STUDIO", "GLOW HOUSE", "NAMITALY  ·  GLOW HOUSE", "PHOTOGRAPHY BY NAMITALY", "WEDDING SNAP  ·  NAMITALY",
                  "SHOT AT GLOW HOUSE", "NAMITALY BRIDAL", "A NAMITALY STORY"]
    KO_STACK = ["너와나", "우리둘", "사랑해", "봄날", "함께", "영원히", "설렘", "첫눈"]
    ZH_STACK = ["一生一世", "爱你", "余生", "执子之手", "白首", "岁月静好", "心动", "良缘"]
    KO = ["우리의 봄날", "너와 나", "오늘부터 우리", "영원히 함께", "설레는 하루", "너의 곁에서", "소중한 순간", "늘 지금처럼"]
    ZHL = ["余生请多指教", "一生一世", "爱你如初", "白首不分离", "甜蜜时光", "岁月静好", "我们结婚啦", "幸福的模样"]
    C = {  # per style: en title, single word, script phrase, three words, quote (2 lines), CJK line/stack and font
        "Hàn Quốc": dict(en=["our spring", "you & me", "always us", "sweet days", "with love", "just us two", "in your arms", "softly yours"],
                         word=["SPRING", "LOVE", "YOURS", "SWEET", "BLOOM", "DEAR", "HUG", "US"],
                         w3=[("YOU", "AND", "ME"), ("ONLY", "US", "TWO"), ("SOFT", "SPRING", "DAYS"), ("HOLD", "MY", "HAND")],
                         q=[("you are my favorite", "kind of morning"), ("little moments,", "big love")], cjk=KO, stack=KO_STACK, f=KRF),
        "Trung Quốc": dict(en=["Love Story", "Forever", "True Love", "Together", "My Love", "The One", "Sweet Heart", "Love Diary"],
                           word=["AMOUR", "LOVE", "BLISS", "DESTINY", "YOURS", "FOREVER", "ONE", "ROMANCE"],
                           w3=[("TWO", "HEARTS", "ONE"), ("LOVE", "IS", "HOME"), ("FOR", "THE", "REST"), ("MEANT", "TO", "BE")],
                           q=[("for the rest of my life", "please take care of me"), ("hand in hand", "until we grow old")],
                           cjk=ZHL, stack=ZH_STACK, f=ZHF),
        "Việt Nam": dict(en=["Happy Wedding", "Just Married", "Our Love Story", "Forever Love", "The Big Day", "Love Forever", "Sweet Love", "Wedding Day"],
                         word=["WEDDING", "LOVE", "FOREVER", "BRIDE", "VOWS", "JOY", "HAPPY", "DAY"],
                         w3=[("JUST", "MARRIED", "TODAY"), ("THE", "BIG", "DAY"), ("LOVE", "WINS", "ALWAYS"), ("HAPPY", "EVER", "AFTER")],
                         q=[("today I marry", "my best friend"), ("and so the adventure", "begins")], cjk=ZHL, stack=ZH_STACK, f=ZHF),
        "Tạp chí": dict(en=["The Love Issue", "Bridal Edit", "Cover Story", "Spring Issue", "The Wedding Edit", "Special Edition", "Vol. 26", "The Bride"],
                        word=["ISSUE", "EDIT", "COVER", "BRIDE", "STYLE", "MODE", "MUSE", "ICON"],
                        w3=[("THE", "LOVE", "ISSUE"), ("BRIDE", "OF THE", "YEAR"), ("COVER", "STORY", "N°07"), ("THE", "NEW", "ROMANCE")],
                        q=[("love never goes", "out of style"), ("the art of", "being together")], cjk=KO, stack=KO_STACK, f=KRF),
        "Viết tay": dict(en=["my favorite chapter", "hand in hand", "here's to us", "still falling", "the start of us", "everyday love", "golden us", "you, always"],
                         word=["LOVE", "YOU", "ALWAYS", "DEAR", "HONEY", "MINE", "OURS", "BLISS"],
                         w3=[("hello", "my", "love"), ("you", "&", "me"), ("our", "little", "world"), ("sweet", "sweet", "love")],
                         q=[("I choose you,", "again and again"), ("you are my", "sunshine")], cjk=ZHL, stack=ZH_STACK, f=ZHF),
        "Tối giản": dict(en=["wedding snap", "quiet love", "soft hours", "the vows", "golden hour", "after the vows", "last dance", "a quiet moment"],
                         word=["QUIET", "SOFT", "PURE", "STILL", "LIGHT", "CALM", "TRUE", "ONE"],
                         w3=[("LESS", "BUT", "TRUE"), ("SLOW", "SOFT", "LOVE"), ("ONE", "QUIET", "DAY"), ("JUST", "THE", "TWO")],
                         q=[("simply,", "us"), ("nothing more,", "nothing less")], cjk=KO, stack=KO_STACK, f=KRF),
        "Phóng sự": dict(en=["Getting Ready", "First Look", "The Vows", "Tea Ceremony", "The Entrance", "Cake & Toast", "First Dance", "Into the Night"],
                         word=["REAL", "CANDID", "LIVE", "FRAME", "ROLL", "TAKE", "SCENE", "DAY"],
                         w3=[("NO", "POSE", "NEEDED"), ("AS", "IT", "HAPPENED"), ("FROM", "MORNING", "TO NIGHT"), ("REAL", "TEARS", "REAL LOVE")],
                         q=[("the moments you were", "too busy to see"), ("nothing staged,", "everything felt")], cjk=ZHL, stack=ZH_STACK, f=ZHF),
        "Nghi lễ": dict(en=["Tea Ceremony", "The Engagement", "Welcoming the Bride", "Family Blessing", "Wedding Ceremony", "The Reception", "Our Vows", "Just Married"],
                        word=["VOWS", "BLESSED", "UNION", "FAMILY", "PROMISE", "TOGETHER", "HONOR", "UNITY"],
                        w3=[("TWO", "FAMILIES", "ONE"), ("TEA", "FOR", "TWO"), ("BLESSED", "AND", "WED"), ("ONE", "PROMISE", "FOREVER")],
                        q=[("two families,", "one love"), ("with the blessing", "of our parents")], cjk=ZHL, stack=["囍", "良缘", "喜结", "百年"], f=ZHF),
    }

    def col(i):
        return INK if i % 3 == 2 else WHITE

    def faint(c):
        return ("#55" if c == WHITE else "#33") + c[3:]

    def turned(cx, cy, along, across, A):
        """Unturned rect of a 90°-turned line centred at (cx, cy): `along` = height it covers, `across` = width it covers."""
        w, h = along / A, across * A
        return [cx - w / 2, cy - h / 2, w, h]

    def emit_t(name, style, A, texts, decos=()):
        import math
        for x in texts:
            r = x["rect"]
            if not x.get("rotation"):
                assert r[0] >= -1e-6 and r[1] >= -1e-6 and r[0] + r[2] <= 1 + 1e-6 and r[1] + r[3] <= 1 + 1e-6, (name, x)
            else:  # same rule as the app: the turned box must stay inside
                a = math.radians(x["rotation"])
                W, H = r[2] * A, r[3]
                bw = (abs(W * math.cos(a)) + abs(H * math.sin(a))) / A
                bh = abs(W * math.sin(a)) + abs(H * math.cos(a))
                cx, cy = r[0] + r[2] / 2, r[1] + r[3] / 2
                assert cx - bw / 2 >= -1e-3 and cx + bw / 2 <= 1 + 1e-3 and cy - bh / 2 >= -1e-3 and cy + bh / 2 <= 1 + 1e-3, (name, x)
        emit({"id": nid(), "kind": "text", "name": name, "aspect": A, "tags": [style, "bố cục mới"], "texts": texts, "decorations": list(decos)})

    def stack_text(s):
        return "\n".join(s)

    def mirror(x, w, m):
        return 1 - x - w if m else x

    def al(a, m):
        return {"left": "right", "right": "left"}.get(a, a) if m else a

    arche = []

    def A1(v, st, c, k):  # vertical CJK column beside an English block
        m, A, extra = v % 2, [1.3, 0.75][(v // 2) % 2], v // 4
        stack = c["stack"][k % len(c["stack"])]
        nch = len(stack)
        colw = 0.16 if A > 1 else 0.24
        t = [txt([mirror(0.04, colw, m), 0.06, colw, 0.88], stack_text(stack), c["f"], min(0.22, 0.8 / nch / 1.15), col(k), lineHeight=1.1)]
        bx = mirror(0.04 + colw + 0.04, 1 - colw - 0.12, m)
        bw = 1 - colw - 0.12
        t += [txt([bx, 0.3 if A > 1 else 0.14, bw, 0.26 if A > 1 else 0.34], c["en"][k], DIDOT[k % len(DIDOT)], 0.16 if A > 1 else 0.11, col(k), align=al("left", m)),
              txt([bx, 0.58 if A > 1 else 0.52, bw, 0.08], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.045 if A > 1 else 0.03, col(k), align=al("left", m), letterSpacingPct=50)]
        decos = [deco("line-01", [bx, 0.7 if A > 1 else 0.64, bw * 0.4, 0.01], col(k))] if extra else []
        if m and decos:
            decos[0]["rect"][0] = bx + bw * 0.6
        return "Cột chữ dọc", A, t, decos
    arche.append(A1)

    def A2(v, st, c, k):  # turned caps line along a side, title across
        m, A, extra = v % 2, [1.0, 1.5][(v // 2) % 2], v // 4
        side = 0.95 if not m else 0.05
        t = [dict(txt(turned(side, 0.5, 0.86, 0.07, A), CAPS_LINES[(k + 3) % 8], CAPS[k % len(CAPS)], 0.07 * A * 0.6, col(k), letterSpacingPct=60), rotation=90 if not m else -90),
             txt([mirror(0.04, 0.8, m), 0.2 if not extra else 0.5, 0.8, 0.34], c["en"][k], ROMAN[k % len(ROMAN)] if extra else DIDOT[k % len(DIDOT)], 0.22, col(k), align=al("left", m)),
             txt([mirror(0.04, 0.8, m), 0.58 if not extra else 0.1, 0.8, 0.1], c["cjk"][k % len(c["cjk"])], c["f"], 0.06, col(k), align=al("left", m), letterSpacingPct=15)]
        return "Chữ xoay cạnh", A, t, [deco("line-01", [mirror(0.04, 0.3, m), 0.74, 0.3, 0.01], col(k))]
    arche.append(A2)

    def A3(v, st, c, k):  # hollow (outlined) big word with solid script across
        m, A, extra = v % 2, [2.2, 1.4][(v // 2) % 2], v // 4
        word = c["word"][k]
        wy, sy = (0.05, 0.32) if not extra else (0.3, 0.02)
        t = [dict(txt([0, wy, 1, 0.55], word, BIG[k % len(BIG)] if extra else DIDOT[k % len(DIDOT)], 0.5, "#00FFFFFF", outline=True,
                      outlineColor=col(k), letterSpacingPct=4), outlineRel=0.008),
             txt([0.1 + (0.25 if m else 0), sy, 0.65, 0.34], c["en"][k].lower(), ROMAN[(k + 2) % len(ROMAN)], 0.26, col(k),
                 align="right" if m else "center"),
             txt([0.15, 0.78 if not extra else 0.88, 0.7, 0.1], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.055, col(k), letterSpacingPct=55)]
        return "Chữ rỗng viền", A, t, []
    arche.append(A3)

    def A4(v, st, c, k):  # staircase of three words
        m, A, extra = v % 2, [1.2, 1.7][(v // 2) % 2], v // 4
        w1, w2, w3 = c["w3"][k % len(c["w3"])]
        t = []
        for j, (w, fam, size) in enumerate(((w1, DIDOT[k % len(DIDOT)], 0.2), (w2, ROMAN[k % len(ROMAN)], 0.24), (w3, DIDOT[(k + 1) % len(DIDOT)], 0.2))):
            x = 0.04 + j * 0.16
            t.append(txt([mirror(x, 0.62, m), 0.04 + j * 0.25, 0.62, 0.26], w, fam, size, col(k), align=al("left", m), letterSpacingPct=6 if j != 1 else 0))
        t.append(txt([mirror(0.04, 0.5, not m), 0.84, 0.5, 0.08], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.045, col(k), align=al("right", m), letterSpacingPct=50))
        if extra:
            t.append(txt([mirror(0.72, 0.24, m), 0.1, 0.24, 0.1], c["stack"][k % len(c["stack"])], c["f"], 0.06, col(k), align=al("right", m)))
        return "Bậc thang", A, t, []
    arche.append(A4)

    def A5(v, st, c, k):  # justified block: every line the same width
        m, A, extra = v % 2, [1.0, 0.6][(v // 2) % 2], v // 4
        w1, w2, w3 = c["w3"][(k + 1) % len(c["w3"])]
        x0, w = (0.1, 0.8) if not m else (0.18, 0.64)
        lines = [(w1, 0.17), (w2, 0.27), (w3, 0.17)]
        t, y = [], 0.04
        for j, (word, h) in enumerate(lines):
            t.append(txt([x0, y, w, h], word.upper(), [BIG, DIDOT, CAPS][j][k % 2], h * 0.9, col(k), letterSpacingPct=3))
            y += h + 0.02
        t.append(txt([x0, y + 0.02, w, 0.08], CAPS_LINES[(k + 2) % 8], CAPS[(k + 1) % len(CAPS)], 0.04, col(k), letterSpacingPct=80))
        if extra:
            t.append(txt([x0, y + 0.13, w, 0.12], c["en"][k].lower(), THIN[k % len(THIN)], 0.1, col(k)))
        return "Khối căn đều", A, t, [deco("line-01", [x0, y - 0.005, w, 0.008], col(k))]
    arche.append(A5)

    def A6(v, st, c, k):  # corner split: big top-left, caption bottom-right
        m, A, extra = v % 2, [1.8, 1.2][(v // 2) % 2], v // 4
        t = [txt([mirror(0.0, 0.7, m), 0.0, 0.7, 0.42], c["en"][k], DIDOT[(k + 3) % len(DIDOT)], 0.3, col(k), align=al("left", m)),
             txt([mirror(0.45, 0.55, m), 0.74, 0.55, 0.1], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.05, col(k), align=al("right", m), letterSpacingPct=50),
             txt([mirror(0.45, 0.55, m), 0.86, 0.55, 0.1], c["cjk"][k % len(c["cjk"])], c["f"], 0.055, col(k), align=al("right", m), letterSpacingPct=12)]
        if extra:
            t.append(txt([mirror(0.0, 0.4, m), 0.46, 0.4, 0.14], c["word"][k].lower(), THIN[k % len(THIN)], 0.12, col(k), align=al("left", m)))
        return "Chia góc", A, t, [deco("line-01", [0.3, 0.66, 0.4, 0.01], col(k))]
    arche.append(A6)

    def A7(v, st, c, k):  # ticket / label in a hairline frame
        m, A, extra = v % 2, [3.0, 1.6][(v // 2) % 2], v // 4
        t = [txt([mirror(0.07, 0.4, m), 0.1, 0.4, 0.14], f"N°{k + 1:02d}", STAMP[0], 0.09, col(k), align=al("left", m)),
             txt([mirror(0.53, 0.4, m), 0.1, 0.4, 0.14], "GLOW HOUSE", CAPS[k % len(CAPS)], 0.07, col(k), align=al("right", m), letterSpacingPct=50),
             txt([0.07, 0.3, 0.86, 0.36], c["en"][k], ROMAN[k % len(ROMAN)] if m else DIDOT[k % len(DIDOT)], 0.28, col(k), align="left" if extra else "center"),
             txt([mirror(0.07, 0.5, m), 0.74, 0.5, 0.14], "NAMITALY STUDIO", CAPS[(k + 1) % len(CAPS)], 0.065, col(k), align=al("left", m), letterSpacingPct=45),
             txt([mirror(0.6, 0.33, m), 0.72, 0.33, 0.16], c["stack"][k % len(c["stack"])], c["f"], 0.08, col(k), align=al("right", m))]
        return "Vé / nhãn", A, t, [deco("frame-09" if A > 2.5 else "frame-02", [0, 0, 1, 1], col(k)),
                                   deco("line-01", [0.07, 0.27, 0.86, 0.01], col(k)), deco("line-01", [0.07, 0.69, 0.86, 0.01], col(k))]
    arche.append(A7)

    def A8(v, st, c, k):  # hairline strip
        m, A, extra = v % 2, [7.0, 5.0][(v // 2) % 2], v // 4
        if not extra:
            short = ["NAMITALY", "GLOW HOUSE", "WEDDING SNAP", "NAMITALY STUDIO"][k % 4] if not m else c["word"][k]
            t = [txt([0.24, 0.27, 0.52, 0.46], short, CAPS[k % len(CAPS)], 0.38, col(k), letterSpacingPct=45),
                 txt([0.84, 0.2, 0.16, 0.6], c["stack"][k % len(c["stack"])], c["f"], 0.4, col(k), align="right")]
            d = [deco("line-01", [0.02, 0.49, 0.2, 0.02], col(k)), deco("line-01", [0.78 if not m else 0.62, 0.49, 0.05, 0.02], col(k))]
        else:
            t = [txt([0.0, 0.0, 0.42, 1.0], c["en"][k], ROMAN[k % len(ROMAN)], 0.7, col(k), align="left" if not m else "right"),
                 txt([0.52, 0.3, 0.48, 0.4], ["NAMITALY", "GLOW HOUSE", "WEDDING SNAP", "NAMITALY STUDIO"][(k + 1) % 4], CAPS[k % len(CAPS)], 0.35, col(k), align="right", letterSpacingPct=45)]
            d = [deco("line-01", [0.44, 0.49, 0.06, 0.02], col(k))]
        return "Dải mảnh", A, t, d
    arche.append(A8)

    def A9(v, st, c, k):  # tall banner
        m, A, extra = v % 2, [0.4, 0.55][(v // 2) % 2], v // 4
        if not extra:
            stack = c["stack"][k % len(c["stack"])]
            t = [txt([0.15, 0.04, 0.7, 0.5], stack_text(stack), c["f"], min(0.12, 0.45 / len(stack) / 1.1), col(k), lineHeight=1.1),
                 txt([0.02, 0.58, 0.96, 0.14], c["en"][k].lower(), THIN[k % len(THIN)], 0.075, col(k)),
                 txt([0.05, 0.86, 0.9, 0.06], "NAMITALY", CAPS[k % len(CAPS)], 0.025, col(k), letterSpacingPct=60)]
            return "Dải dọc cao", A, t, [deco("line-01", [0.35, 0.78, 0.3, 0.005], col(k))]
        t = [dict(txt(turned(0.5 + (0.12 if m else -0.12), 0.42, 0.78, 0.3, A), c["en"][k].upper(), DIDOT[k % len(DIDOT)], 0.3 * A * 0.55, col(k),
                      letterSpacingPct=12), rotation=90 if not m else -90),
             txt([0.6 if not m else 0.05, 0.06, 0.35, 0.4], stack_text(c["stack"][k % len(c["stack"])]), c["f"], 0.06, col(k), lineHeight=1.1),
             txt([0.05, 0.88, 0.9, 0.06], "GLOW HOUSE", CAPS[k % len(CAPS)], 0.025, col(k), letterSpacingPct=60)]
        return "Dải dọc cao", A, t, []
    arche.append(A9)

    def A10(v, st, c, k):  # tilted script over caps
        m, A, extra = v % 2, [2.0, 1.0][(v // 2) % 2], v // 4
        ang = -8 if not m else 7
        if not m:
            t = [dict(txt([0.08, 0.12, 0.84, 0.46], c["en"][k], ROMAN[(k + 1) % len(ROMAN)], 0.3, col(k)), rotation=ang),
                 txt([0.15, 0.66, 0.7, 0.1], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.05, col(k), letterSpacingPct=60)]
        else:
            t = [dict(txt([0.04, 0.12, 0.7, 0.4], c["en"][k], ROMAN[(k + 1) % len(ROMAN)], 0.28, col(k), align="left"), rotation=ang),
                 txt([0.4, 0.6, 0.56, 0.1], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.05, col(k), align="right", letterSpacingPct=60)]
        if extra:
            t.append(txt([0.35, 0.8, 0.3, 0.14], c["stack"][k % len(c["stack"])], c["f"], 0.07, col(k)))
        return "Chữ nghiêng", A, t, [deco("line-01", [0.42, 0.62, 0.16, 0.01], col(k))]
    arche.append(A10)

    def A11(v, st, c, k):  # faint giant glyph behind
        m, A, extra = v % 2, [1.3, 1.0][(v // 2) % 2], v // 4
        glyph = ["&", "N°"][(v + k) % 2] if not extra else c["cjk"][k % len(c["cjk"])][0]
        gf = DIDOT[k % len(DIDOT)] if not extra else c["f"]
        t = [txt([mirror(0.0, 0.6, m), 0.0, 0.6, 1.0], glyph, gf, 0.9, faint(col(k))),
             txt([mirror(0.3, 0.7, m), 0.3 if not extra else 0.06, 0.7, 0.26], c["en"][k], ROMAN[k % len(ROMAN)], 0.2, col(k), align=al("left", m)),
             txt([mirror(0.3, 0.7, m), 0.6 if not extra else 0.86, 0.7, 0.08], CAPS_LINES[(k + 5) % 8], CAPS[k % len(CAPS)], 0.04, col(k), align=al("left", m), letterSpacingPct=55)]
        return "Ký tự lớn mờ", A, t, []
    arche.append(A11)

    def A12(v, st, c, k):  # two columns split by a vertical hairline
        m, A, extra = v % 2, [2.4, 1.6][(v // 2) % 2], v // 4
        left = [txt([mirror(0.0, 0.46, m), 0.18, 0.46, 0.4], c["en"][k], ROMAN[k % len(ROMAN)] if not extra else DIDOT[k % len(DIDOT)], 0.3, col(k), align=al("right", m)),
                txt([mirror(0.0, 0.46, m), 0.62, 0.46, 0.12], c["cjk"][k % len(c["cjk"])], c["f"], 0.07, col(k), align=al("right", m))]
        right = [txt([mirror(0.54, 0.46, m), 0.2 + j * 0.2, 0.46, 0.12], line, CAPS[(k + j) % len(CAPS)], 0.06, col(k), align=al("left", m), letterSpacingPct=45)
                 for j, line in enumerate(("NAMITALY STUDIO", "GLOW HOUSE", ["WEDDING SNAP", "PRE-WEDDING", "THE BIG DAY", "SEASON 07"][k % 4]))]
        if extra:
            left.append(txt([mirror(0.0, 0.46, m), 0.04, 0.46, 0.12], c["word"][k], CAPS[k % len(CAPS)], 0.06, col(k), align=al("right", m), letterSpacingPct=60))
        return "Hai cột", A, left + right, [deco("line-06", [0.497, 0.1, 0.006, 0.8], col(k))]
    arche.append(A12)

    def A13(v, st, c, k):  # quote with faint marks
        m, A, extra = v % 2, [1.6, 0.75][(v // 2) % 2], v // 4
        q1, q2 = c["q"][k % len(c["q"])]
        t = [txt([mirror(0.0, 0.25, m), 0.0, 0.25, 0.4], "“", DIDOT[0], 0.4, faint(col(k)), align=al("left", m)),
             txt([0.06, 0.24 if not extra else 0.38, 0.88, 0.2], q1, DIDOT[(k + 4) % len(DIDOT)] if not extra else ROMAN[k % len(ROMAN)], 0.13 if A > 1 else 0.09, col(k), align=al("left", m)),
             txt([0.06, 0.45 if not extra else 0.56, 0.88, 0.2], q2, DIDOT[(k + 4) % len(DIDOT)] if not extra else ROMAN[k % len(ROMAN)], 0.13 if A > 1 else 0.09, col(k), align=al("left", m)),
             txt([0.06, 0.74 if not extra else 0.08, 0.88, 0.08], "—  NAMITALY", CAPS[k % len(CAPS)], 0.045 if A > 1 else 0.025, col(k), align=al("right", m), letterSpacingPct=55)]
        return "Trích dẫn", A, t, []
    arche.append(A13)

    def A14(v, st, c, k):  # 2×2 letter grid with script across
        m, A, extra = v % 2, [1.0, 0.6][(v // 2) % 2], v // 4
        four = ["LOVE", "OURS", "SOUL", "VOWS", "HOME", "DUET", "KISS", "ONLY"][(k + v) % 8]
        fam = BIG[k % len(BIG)] if not extra else DIDOT[k % len(DIDOT)]
        t = [txt([0.06, 0.04, 0.88, 0.38], four[:2], fam, 0.36, col(k), letterSpacingPct=30, align=al("left", m)),
             txt([0.06, 0.42, 0.88, 0.38], four[2:], fam, 0.36, col(k), letterSpacingPct=30, align=al("right", m)),
             txt([0.05, 0.3 if not extra else 0.78, 0.9, 0.2 if extra else 0.24], c["en"][k].lower(), ROMAN[(k + 3) % len(ROMAN)], 0.14 if extra else 0.16, col(k)),
             txt([0.1, 0.86 if not extra else 0.0, 0.8, 0.06 if extra else 0.08], CAPS_LINES[k], CAPS[k % len(CAPS)], 0.035, col(k), letterSpacingPct=60)]
        return "Chữ cái lưới", A, t, []
    arche.append(A14)

    def A15(v, st, c, k):  # caption post: hashtag, lowercase headline, handle
        m, A, extra = v % 2, [1.8, 1.2][(v // 2) % 2], v // 4
        t = [txt([mirror(0.0, 0.5, m), 0.02, 0.5, 0.1], "#glowhouse  #namitaly", CAPS[k % len(CAPS)], 0.05, col(k), align=al("left", m)),
             txt([mirror(0.0, 0.92, m), 0.16, 0.92, 0.3], c["en"][k].lower(), GEO[k % len(GEO)], 0.22, col(k), align=al("left", m)),
             txt([mirror(0.0, 0.92, m), 0.5, 0.92, 0.18], c["cjk"][k % len(c["cjk"])], c["f"], 0.1, col(k), align=al("left", m)),
             txt([mirror(0.5, 0.5, m), 0.86, 0.5, 0.1], "@namitaly.studio", CAPS[(k + 2) % len(CAPS)], 0.05, col(k), align=al("right", m))]
        decos = [deco("line-01", [mirror(0.0, 0.2, m), 0.76, 0.2, 0.01], col(k))] if extra else []
        return "Chú thích bài đăng", A, t, decos
    arche.append(A15)

    def A16(v, st, c, k):  # hollow numeral + title
        m, A, extra = v % 2, [1.8, 1.25][(v // 2) % 2], v // 4
        num = f"{(k * 3 + v) % 12 + 1:02d}"
        t = [dict(txt([mirror(0.0, 0.42, m), 0.04, 0.42, 0.9], num, DIDOT[k % len(DIDOT)] if not extra else BIG[k % len(BIG)], 0.8, "#00FFFFFF",
                      outline=True, outlineColor=col(k), align=al("left", m)), outlineRel=0.007),
             txt([mirror(0.45, 0.53, m), 0.2, 0.53, 0.3], c["en"][k], DIDOT[(k + 2) % len(DIDOT)], 0.2, col(k), align=al("left", m)),
             txt([mirror(0.45, 0.53, m), 0.54, 0.53, 0.1], c["cjk"][k % len(c["cjk"])], c["f"], 0.07, col(k), align=al("left", m), letterSpacingPct=12),
             txt([mirror(0.45, 0.53, m), 0.72 if not extra else 0.06, 0.53, 0.08], "CHAPTER  ·  NAMITALY", CAPS[k % len(CAPS)], 0.045, col(k), align=al("left", m), letterSpacingPct=55)]
        return "Số rỗng", A, t, []
    arche.append(A16)

    for a, fn in enumerate(arche):
        for v in range(8):
            st = STYLES[(a * 3 + v) % len(STYLES)]
            k = (a + v * 5) % 8
            name, A, texts, decos = fn(v, st, C[st], k)
            emit_t(f"{name} · {C[st]['en'][k]}", st, A, texts, decos)

# --------------------------------------------------------------------------- Dec 2026: spread mixer for auto albums
def album_mix_templates():
    """Spreads built from two page layouts (left × right), so a long album never runs out of fresh layouts for any
    photo count. Page layouts work in millimetres: 15 mm safe margin, 4 mm gutters, nothing on the fold."""
    n = [0]

    def nid():
        n[0] += 1
        return f"album-mx-{n[0]:03d}"

    def page_layouts(pw, ph):
        """code -> list of frames in page units (0–1)."""
        m, g = 15.0, 4.0
        mx, my, gx, gy = m / pw, m / ph, g / pw, g / ph
        W, H = 1 - 2 * mx, 1 - 2 * my
        L = {}
        L["0"] = []
        L["1a"] = [[0, 0, 1, 1]]                                             # full bleed
        L["1b"] = [[mx, my, W, H]]                                           # inset
        L["1c"] = [[0.2, 0.22, 0.6, 0.6 * pw / ph * (1 if pw < ph else 0.75)]]  # small, centred high
        L["1d"] = [[mx, my, W, H * 0.68]]                                    # top two thirds, quiet foot
        L["2a"] = [[mx, my, W, (H - gy) / 2], [mx, my + (H + gy) / 2, W, (H - gy) / 2]]
        L["2b"] = [[mx, my, (W - gx) / 2, H], [mx + (W + gx) / 2, my, (W - gx) / 2, H]]
        L["2c"] = [[mx, my, W * 0.72, H * 0.6], [mx + W * 0.42, my + H * 0.6 + gy, W * 0.58, H * 0.4 - gy]]
        L["3a"] = [[mx, my, W, H * 0.58]] + [[mx + c * (W + gx) / 2, my + H * 0.58 + gy, (W - gx) / 2, H * 0.42 - gy] for c in range(2)]
        L["3b"] = [[mx + c * (W + gx) / 3, my, (W - 2 * gx) / 3, H] for c in range(3)]
        L["3c"] = [[mx, my + r * (H + gy) / 2, W * 0.45 - gx / 2, (H - gy) / 2] for r in range(2)] + [[mx + W * 0.45 + gx / 2, my, W * 0.55 - gx / 2, H]]
        L["4a"] = [[mx + c * (W + gx) / 2, my + r * (H + gy) / 2, (W - gx) / 2, (H - gy) / 2] for r in range(2) for c in range(2)]
        L["4b"] = [[mx, my, W, H * 0.62]] + [[mx + c * (W + 2 * gx) / 3, my + H * 0.62 + gy, (W - 2 * gx) / 3, H * 0.38 - gy] for c in range(3)]
        L["5a"] = [[mx, my, W, H * 0.48]] + [[mx + c * (W + gx) / 2, my + H * 0.48 + gy + r * (H * 0.52 - gy + gy) / 2, (W - gx) / 2, (H * 0.52 - 2 * gy) / 2]
                                              for r in range(2) for c in range(2)]
        L["6a"] = [[mx + c * (W + gx) / 2, my + r * (H + 2 * gy) / 3, (W - gx) / 2, (H - 2 * gy) / 3] for r in range(3) for c in range(2)]
        return L

    PAIRS = {2: [("1b", "1b"), ("1a", "1c"), ("1c", "1a"), ("1d", "1b"), ("0", "2a"), ("2b", "0"), ("1a", "1b"), ("1b", "1d")],
             3: [("1a", "2a"), ("2a", "1a"), ("1b", "2c"), ("2c", "1b"), ("1c", "2b"), ("0", "3a"), ("1b", "2b"), ("2b", "1d")],
             4: [("1a", "3a"), ("3a", "1a"), ("2a", "2a"), ("2c", "2c"), ("1b", "3c"), ("3c", "1b"), ("0", "4a"), ("2b", "2a")],
             5: [("1a", "4a"), ("4a", "1a"), ("2a", "3a"), ("3a", "2a"), ("1b", "4b"), ("4b", "1b"), ("2c", "3c"), ("3b", "2b")],
             6: [("3a", "3a"), ("2a", "4a"), ("4a", "2a"), ("1a", "5a"), ("5a", "1a"), ("3b", "3b"), ("3c", "3c"), ("0", "6a")],
             7: [("3a", "4a"), ("4a", "3a"), ("2a", "5a"), ("5a", "2a"), ("1a", "6a"), ("6a", "1a"), ("3c", "4b"), ("4b", "3c")],
             8: [("4a", "4a"), ("4b", "4b"), ("3a", "5a"), ("5a", "3a"), ("2a", "6a"), ("6a", "2a"), ("4a", "4b"), ("4b", "4a")],
             9: [("4a", "5a"), ("5a", "4a"), ("3c", "6a"), ("6a", "3c")],
             10: [("5a", "5a"), ("4a", "6a"), ("6a", "4a"), ("4b", "6a")]}
    for key, (pw, ph) in ALBUM_PAGES.items():
        sa = 2 * pw / ph
        Lp = page_layouts(pw, ph)
        sz = key.replace('-p', ' dọc').replace('-l', ' ngang')
        for count, pairs in PAIRS.items():
            for a, b in pairs:
                frames = [[f[0] * 0.5, f[1], f[2] * 0.5, f[3]] for f in Lp[a]] + [[0.5 + f[0] * 0.5, f[1], f[2] * 0.5, f[3]] for f in Lp[b]]
                assert len(frames) == count, (a, b)
                texts = []
                if not Lp[a]:  # a quiet page gets a small signature
                    texts.append(brand([0.12, 0.9, 0.26, 0.025], 0.011, count, align="left"))
                if not Lp[b]:
                    texts.append(brand([0.62, 0.9, 0.26, 0.025], 0.011, count, align="right"))
                emit({"id": nid(), "kind": "album", "name": f"Trang đôi {count} ảnh · {a}+{b} ({sz})", "aspect": round(sa, 4), "spread": True,
                      "tags": [key, "nhịp", f"{count} ảnh"], "slots": slots(frames, sa), "texts": texts, "decorations": []})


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
    fanpage_templates()
    variety_text_templates()
    album_mix_templates()
    print(counts, sum(counts.values()))


main()
