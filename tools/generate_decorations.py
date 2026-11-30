#!/usr/bin/env python3
"""Minimal ornaments for NI Editor (assets/decorations): hairlines, plain frames and small marks only,
in the clean Korean/Chinese editorial style. Everything uses currentColor so the app can tint it."""
import json, math, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "decorations")
items = []
S = 'fill="none" stroke="currentColor" stroke-linecap="butt" stroke-linejoin="miter"'
F = 'fill="currentColor" stroke="none"'


def f(x):
    return f"{x:.2f}".rstrip("0").rstrip(".")


def save(id_, group, w, h, body):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {f(w)} {f(h)}" width="{f(w)}" height="{f(h)}" '
           f'color="#000000">{body}</svg>\n')
    open(os.path.join(OUT, id_ + ".svg"), "w").write(svg)
    items.append({"id": id_, "group": group, "aspect": round(w / h, 4)})


def main():
    os.makedirs(OUT, exist_ok=True)
    for fn in os.listdir(OUT):
        if fn.endswith(".svg"):
            os.remove(os.path.join(OUT, fn))
    W, H, cy = 400, 20, 10
    # ---- lines
    save("line-01", "line", W, H, f'<line {S} stroke-width="1" x1="0" y1="{cy}" x2="{W}" y2="{cy}"/>')
    save("line-02", "line", W, H, f'<line {S} stroke-width="1" x1="0" y1="{cy - 2.5}" x2="{W}" y2="{cy - 2.5}"/><line {S} stroke-width="1" x1="0" y1="{cy + 2.5}" x2="{W}" y2="{cy + 2.5}"/>')
    save("line-03", "line", 120, H, f'<line {S} stroke-width="1.2" x1="0" y1="{cy}" x2="120" y2="{cy}"/>')
    save("line-04", "line", W, H, f'<line fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-dasharray="0.1 9" x1="0" y1="{cy}" x2="{W}" y2="{cy}"/>')
    save("line-05", "line", W, H, f'<line {S} stroke-width="1" x1="0" y1="{cy}" x2="{W / 2 - 10}" y2="{cy}"/><line {S} stroke-width="1" x1="{W / 2 + 10}" y1="{cy}" x2="{W}" y2="{cy}"/><circle {F} cx="{W / 2}" cy="{cy}" r="2.2"/>')
    save("line-06", "line", H, W, f'<line {S} stroke-width="1" x1="{cy}" y1="0" x2="{cy}" y2="{W}"/>')
    save("line-07", "line", W, H, f'<line {S} stroke-width="1" x1="0" y1="{cy}" x2="{W * 0.3}" y2="{cy}"/><line {S} stroke-width="1" x1="{W * 0.7}" y1="{cy}" x2="{W}" y2="{cy}"/>')
    save("line-08", "line", W, H, f'<line {S} stroke-width="2.4" x1="0" y1="{cy - 2}" x2="{W}" y2="{cy - 2}"/><line {S} stroke-width="1" x1="0" y1="{cy + 3}" x2="{W}" y2="{cy + 3}"/>')
    # ---- frames
    FW, FH, m = 300, 400, 2
    save("frame-01", "frame", FW, FH, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="{FW - 2 * m}" height="{FH - 2 * m}"/>')
    save("frame-02", "frame", FW, FH, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="{FW - 2 * m}" height="{FH - 2 * m}"/><rect {S} stroke-width="1" x="10" y="10" width="{FW - 20}" height="{FH - 20}"/>')
    save("frame-03", "frame", FW, FH, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="{FW - 2 * m}" height="{FH - 2 * m}" rx="18"/>')
    save("frame-04", "frame", FW, FH, f'<path {S} stroke-width="1" d="M{m} {FH - m} V150 A{FW / 2 - m} {FW / 2 - m} 0 0 1 {FW - m} 150 V{FH - m} Z"/>')
    save("frame-05", "frame", FW, FH, f'<ellipse {S} stroke-width="1" cx="{FW / 2}" cy="{FH / 2}" rx="{FW / 2 - m}" ry="{FH / 2 - m}"/>')
    save("frame-06", "frame", 400, 400, f'<circle {S} stroke-width="1" cx="200" cy="200" r="198"/>')
    save("frame-07", "frame", 400, 400, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="396" height="396"/>')
    b = 40
    save("frame-08", "frame", FW, FH, f'<path {S} stroke-width="1.2" d="M{m} {b} V{m} H{b} M{FW - b} {m} H{FW - m} V{b} M{FW - m} {FH - b} V{FH - m} H{FW - b} M{b} {FH - m} H{m} V{FH - b}"/>')
    save("frame-09", "frame", 400, 120, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="396" height="116"/>')
    save("frame-10", "frame", FW, FH, f'<path {S} stroke-width="1" d="M{FW * 0.3} {m} H{m} V{FH - m} H{FW - m} V{m} H{FW * 0.7}"/>')
    save("frame-11", "frame", 400, 120, f'<rect {S} stroke-width="1" x="{m}" y="{m}" width="396" height="116" rx="58"/>')
    # ---- small marks
    save("mark-01", "mark", 20, 20, f'<circle {F} cx="10" cy="10" r="4"/>')
    save("mark-02", "mark", 40, 40, f'<line {S} stroke-width="1.2" x1="20" y1="4" x2="20" y2="36"/><line {S} stroke-width="1.2" x1="4" y1="20" x2="36" y2="20"/>')
    save("mark-03", "mark", 20, 20, f'<rect {F} x="5" y="5" width="10" height="10"/>')
    save("mark-04", "mark", 80, 20, f'<line {S} stroke-width="1.2" x1="2" y1="10" x2="76" y2="10"/><path {S} stroke-width="1.2" d="M68 4 L77 10 L68 16"/>')
    save("mark-05", "mark", 20, 40, f'<line {S} stroke-width="1.2" x1="16" y1="2" x2="4" y2="38"/>')
    save("mark-06", "mark", 40, 40, f'<circle {S} stroke-width="1.2" cx="20" cy="20" r="17"/>')
    save("mark-07", "mark", 40, 40, "".join(
        f'<line {S} stroke-width="1.1" x1="{f(20 + 16 * math.cos(a))}" y1="{f(20 + 16 * math.sin(a))}" x2="{f(20 - 16 * math.cos(a))}" y2="{f(20 - 16 * math.sin(a))}"/>'
        for a in (math.pi / 2, math.pi / 2 + math.pi / 3, math.pi / 2 + 2 * math.pi / 3)))
    json.dump(items, open(os.path.join(OUT, "index.json"), "w"), indent=1)
    from collections import Counter
    print(len(items), Counter(i["group"] for i in items))


main()
