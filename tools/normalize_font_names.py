#!/usr/bin/env python3
"""Make every bundled font register under exactly the family name that assets/fonts/manifest.json (and therefore the
templates) use, on every platform:
  * drop localized family/subfamily records (Windows would otherwise expose 'Nanum Myeongjo' as '나눔명조');
  * rename the family when the file's own name differs from the manifest ('NanumMyeongjo' -> 'Nanum Myeongjo').
fontconfig ignores spaces when matching, so these mismatches only show up on Windows and macOS.
Usage: normalize_font_names.py   (processes every font listed in the manifest)"""
import json, os
from fontTools.ttLib import TTFont

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "fonts")
FAMILY_IDS = {1, 2, 4, 16, 17}


def normalize(path, family):
    font = TTFont(path)
    names = font["name"]
    changed = False
    english = {r.nameID for r in names.names if r.platformID == 3 and r.langID == 0x409}
    keep = [r for r in names.names
            if not (r.nameID in FAMILY_IDS and 1 in english and
                    ((r.platformID == 3 and r.langID != 0x409) or (r.platformID == 1 and r.langID != 0)))]
    if len(keep) != len(names.names):
        names.names, changed = keep, True
    current = str(names.getName(16, 3, 1, 0x409) or names.getName(1, 3, 1, 0x409))
    if current != family:
        sub = str(names.getName(17, 3, 1, 0x409) or names.getName(2, 3, 1, 0x409) or "Regular")
        legacy_sub = str(names.getName(2, 3, 1, 0x409) or "Regular")
        legacy_family = family if legacy_sub in ("Regular", "Bold", "Italic", "Bold Italic") else f"{family} {sub}"
        for rec in list(names.names):
            if rec.nameID == 1:
                rec.string = legacy_family
            elif rec.nameID == 16:
                rec.string = family
            elif rec.nameID == 4:
                rec.string = family if sub == "Regular" else f"{family} {sub}"
        changed = True
    if changed:
        font.save(path)
    return changed


def main(_=None):
    manifest = json.load(open(os.path.join(ROOT, "manifest.json"), encoding="utf-8"))
    total = changed = 0
    for entry in manifest:
        for rel in entry["files"]:
            total += 1
            if normalize(os.path.join(ROOT, rel), entry["family"]):
                changed += 1
                print("normalized", rel)
    print(f"{changed} of {total} fonts changed")


if __name__ == "__main__":
    main()
