#!/usr/bin/env python3
"""Download candidate Google Fonts families, keep only commercially usable fonts that cover every
Vietnamese letter, and write assets/fonts/manifest.json."""
import json, os, re, shutil, sys, urllib.request
from fontTools.ttLib import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "fonts")
CACHE = os.path.join(ROOT, "build", "font-cache")
RAW = "https://raw.githubusercontent.com/google/fonts/main"

def vietnamese_sample():
    bases = "aăâeêioôơuưy"
    tones = ["", "̀", "́", "̉", "̃", "̣"]
    import unicodedata
    chars = set("đĐ")
    for b in bases:
        for t in tones:
            for c in (b, b.upper()):
                chars.add(unicodedata.normalize("NFC", c + t))
    return "".join(sorted(chars))

SAMPLE = vietnamese_sample()

def fetch(url, dest):
    if os.path.exists(dest):
        return True
    try:
        with urllib.request.urlopen(url, timeout=30) as r:
            data = r.read()
    except Exception:
        return False
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    with open(dest, "wb") as f:
        f.write(data)
    return True

def metadata(family):
    slug = re.sub(r"[^a-z0-9]", "", family.lower())
    for lic in ("ofl", "apache"):
        dest = os.path.join(CACHE, lic, slug, "METADATA.pb")
        if fetch(f"{RAW}/{lic}/{slug}/METADATA.pb", dest):
            return lic, slug, open(dest, encoding="utf-8").read()
    return None, None, None

def pick_files(meta):
    fonts = re.findall(r'fonts \{(.*?)\n\}', meta, re.S)
    entries = []
    for f in fonts:
        fn = re.search(r'filename: "([^"]+)"', f).group(1)
        style = re.search(r'style: "([^"]+)"', f).group(1)
        weight = int(re.search(r'weight: (\d+)', f).group(1))
        entries.append((fn, style, weight))
    variable = [e for e in entries if "[" in e[0]]
    if variable:
        return sorted({e[0] for e in variable})
    keep = [e[0] for e in entries if (e[1], e[2]) in {("normal", 400), ("italic", 400), ("normal", 700)}]
    return keep or [entries[0][0]]

def covers(path):
    cmap = TTFont(path, lazy=True).getBestCmap() or {}
    return all(ord(c) in cmap for c in SAMPLE)

def instantiate(src, fn, fam_dir, regular_only=False):
    """Variable fonts often default to their Thin master; ship static Regular (400) and Bold (700) instead."""
    from fontTools.varLib import instancer
    out = []
    base = fn.split("[")[0].rstrip("-")
    italic = "Italic" in fn
    font = TTFont(src)
    axes = {a.axisTag: a for a in font["fvar"].axes}
    for weight, label in ((400, "Italic" if italic else "Regular"), (700, "BoldItalic" if italic else "Bold")):
        loc = {}
        if "wght" in axes:
            loc["wght"] = max(axes["wght"].minValue, min(axes["wght"].maxValue, weight))
        elif weight == 700:
            continue
        if regular_only and weight == 700:
            continue
        for tag, a in axes.items():
            if tag != "wght":
                loc[tag] = a.defaultValue
        try:
            inst = instancer.instantiateVariableFont(TTFont(src), loc, updateFontNames=True)
        except ValueError:
            inst = instancer.instantiateVariableFont(TTFont(src), loc)
            for rec in inst["name"].names:
                if rec.nameID == 2:
                    rec.string = label.replace("BoldItalic", "Bold Italic")
            inst["OS/2"].usWeightClass = weight
        root = base.replace("-Italic", "")
        name = f"{root}-{label}.ttf"
        inst.save(os.path.join(OUT, fam_dir, name))
        out.append(f"{fam_dir}/{name}")
    return out

def main():
    cands = json.load(open(os.path.join(ROOT, "tools", "font_candidates.json"), encoding="utf-8"))
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(OUT)
    manifest, seen, rejected = [], set(), []
    for category, families in cands.items():
        for fam in families:
            if fam in seen:
                continue
            seen.add(fam)
            lic, slug, meta = metadata(fam)
            if not meta:
                print(f"  - {fam}: not found"); continue
            files = pick_files(meta)
            local = []
            for fn in files:
                dest = os.path.join(CACHE, lic, slug, fn)
                if fetch(f"{RAW}/{lic}/{slug}/{fn}", dest):
                    local.append((fn, dest))
            if not local:
                print(f"  - {fam}: download failed"); continue
            cjk = category == "cjk"
            if cjk:
                local = local[:1]  # accent fonts: regular weight only, they are large
            if not cjk and not covers(local[0][1]):
                rejected.append(local[0][1]); print(f"  - {fam}: thiếu dấu tiếng Việt"); continue
            lic_name = "OFL.txt" if lic == "ofl" else "LICENSE.txt"
            lic_dest = os.path.join(CACHE, lic, slug, lic_name)
            if not fetch(f"{RAW}/{lic}/{slug}/{lic_name}", lic_dest):
                print(f"  - {fam}: no license file"); continue
            fam_dir = fam.replace(" ", "")
            os.makedirs(os.path.join(OUT, fam_dir), exist_ok=True)
            rel = []
            for fn, src in local:
                if not cjk and not covers(src):
                    continue
                if "[" in fn:
                    rel += instantiate(src, fn, fam_dir, regular_only=cjk)
                else:
                    shutil.copy(src, os.path.join(OUT, fam_dir, fn)); rel.append(f"{fam_dir}/{fn}")
            shutil.copy(lic_dest, os.path.join(OUT, fam_dir, lic_name))
            manifest.append({"family": fam, "category": category, "files": rel,
                             "license": "OFL" if lic == "ofl" else "Apache-2.0",
                             "licenseFile": f"{fam_dir}/{lic_name}"})
            print(f"  + {fam} ({category})")
    json.dump(manifest, open(os.path.join(OUT, "manifest.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    import normalize_font_names  # English-only family names, so Windows registers the same family names as Linux/macOS
    normalize_font_names.main([])
    if rejected:
        shutil.copy(rejected[0], os.path.join(ROOT, "tests", "data", "non_vietnamese.ttf"))
    counts = {c: sum(1 for m in manifest if m["category"] == c) for c in cands}
    print("Tổng:", len(manifest), counts)
    if len(manifest) < 50 or min(v for k, v in counts.items() if k != "cjk") < 8 or counts.get("cjk", 0) < 2:
        sys.exit(1)

if __name__ == "__main__":
    main()
