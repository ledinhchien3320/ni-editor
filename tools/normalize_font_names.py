#!/usr/bin/env python3
"""Drop localized family/subfamily name records so every bundled font registers under its English name on all
platforms (Windows otherwise exposes e.g. 'Nanum Myeongjo' as '나눔명조'). Usage: normalize_font_names.py [files…]"""
import glob, os, sys
from fontTools.ttLib import TTFont

FAMILY_IDS = {1, 2, 4, 16, 17}


def normalize(path):
    font = TTFont(path)
    names = font["name"]
    english = {r.nameID for r in names.names if r.platformID == 3 and r.langID == 0x409}
    before = len(names.names)
    names.names = [r for r in names.names
                   if not (r.nameID in FAMILY_IDS and 1 in english and
                           ((r.platformID == 3 and r.langID != 0x409) or (r.platformID == 1 and r.langID != 0)))]
    if len(names.names) != before:
        font.save(path)
        return True
    return False


def main(paths):
    root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "fonts")
    paths = paths or glob.glob(os.path.join(root, "**", "*.[ot]tf"), recursive=True)
    changed = [p for p in paths if normalize(p)]
    for p in changed:
        print("normalized", os.path.relpath(p, root))
    print(f"{len(changed)} of {len(paths)} fonts changed")


if __name__ == "__main__":
    main(sys.argv[1:])
