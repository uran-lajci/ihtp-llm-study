#!/usr/bin/env python3
"""The two figures of the main experiment (PAPER_STRUCTURE.md, Figures 1 and 2).

Figure 1, fig_specialists_heatmap: the 30 specialists (rows) on the 30 public instances (columns).
  Colour: gap of the median cost of 10 runs to the best known score, in bins. A cell with a dark
  frame is a specialist on its own focus instance. A cross marks a pair without a median (5 or
  more of the 10 runs infeasible).
Figure 2, fig_public_hidden: mean rank among the 40 solvers on the public instances (x) against
  the hidden instances (y), one point per solver, generalists and specialists marked.

Input: results/main/summary/specialists_public_gap.csv and solvers.csv (from analyze_main.py).
Output: SVG files in results/main/summary/, written as plain SVG (no plotting library), and PNG
files next to them when librsvg and cairo are installed.

usage: plot_main.py        (after analyze_main.py)
"""
import csv
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from plot_e3 import render_png   # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
SUM = ROOT / "results" / "main" / "summary"

INK, INK2, GRID, AXIS, SURFACE = "#191919", "#666666", "#e7e7e7", "#c2c2c2", "#ffffff"
BLUE, ORANGE = "#257de0", "#f47230"                     # categorical slots 1 and 2
FONT = 'font-family="DejaVu Sans, Arial, Helvetica, sans-serif"'
# Gap bins: two blue steps below the best known score, five red steps above it (one hue per side,
# light to dark with the distance from zero).
BINS = [(-1e9, -1, "#338ced", "below −1"), (-1, 0, "#b6d5f8", "−1 to 0"),
        (0, 1, "#fde4e4", "0 to 1"), (1, 2, "#f8b9b9", "1 to 2"), (2, 4, "#f18384", "2 to 4"),
        (4, 8, "#dc3c3d", "4 to 8"), (8, 1e9, "#8f2223", "8 or more")]


def read(name):
    with open(SUM / name, newline="") as f:
        return list(csv.DictReader(f))


def text(x, y, s, size=10, anchor="start", fill=INK2, extra=""):
    return f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" fill="{fill}" {extra}>{s}</text>'


def save(name, w, h, body):
    svg = SUM / f"{name}.svg"
    svg.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" {FONT}>\n'
                   f'<rect width="{w}" height="{h}" fill="{SURFACE}"/>\n' + "\n".join(body) + "\n</svg>\n")
    print(svg)
    render_png(svg, SUM / f"{name}.png", w, h, scale=3)


def heatmap():
    rows = read("specialists_public_gap.csv")
    insts = [k for k in rows[0] if k != "solver"]
    cell, pitch, left, top = 17, 18.5, 74, 52
    grid = pitch * len(insts)
    w, h = int(left + grid + 196), int(top + grid + 14)
    out = [text(left + grid / 2, 16, "Public instance", 11, "middle", INK),
           text(0, 0, "Specialist (focus instance of its session)", 11, "middle", INK,
                f'transform="translate(16,{top + grid / 2:.1f}) rotate(-90)"')]
    for k, i in enumerate(insts):
        out.append(text(left + k * pitch + cell / 2, top - 7, i[1:], 9, "middle"))
    counts = [0] * len(BINS)
    missing = 0
    for r, row in enumerate(rows):
        focus = row["solver"].split("-")[0]
        y = top + r * pitch
        out.append(text(left - 8, y + cell / 2 + 3.2, focus, 9, "end"))
        for k, i in enumerate(insts):
            x = left + k * pitch
            if row[i] == "":
                missing += 1
                out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{cell}" height="{cell}" rx="2" fill="{SURFACE}" stroke="{AXIS}" stroke-width="1"/>')
                out.append(f'<path d="M{x + 5:.1f} {y + 5:.1f} L{x + cell - 5:.1f} {y + cell - 5:.1f} M{x + cell - 5:.1f} {y + 5:.1f} L{x + 5:.1f} {y + cell - 5:.1f}" stroke="{INK2}" stroke-width="1.4" stroke-linecap="round"/>')
            else:
                g = float(row[i])
                b = next(n for n, (lo, hi, _, _) in enumerate(BINS) if lo <= g < hi)
                counts[b] += 1
                out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{cell}" height="{cell}" rx="2" fill="{BINS[b][2]}"/>')
            if i == focus:
                out.append(f'<rect x="{x + 0.9:.1f}" y="{y + 0.9:.1f}" width="{cell - 1.8}" height="{cell - 1.8}" rx="1.5" fill="none" stroke="{INK}" stroke-width="1.8"/>')
    # legend
    lx, ly = left + grid + 24, top + 4
    out.append(text(lx, ly + 4, "Gap to the best known", 10.5, fill=INK))
    out.append(text(lx, ly + 18, "score (%)", 10.5, fill=INK))
    for n, (_, _, colour, label) in enumerate(BINS):
        y = ly + 32 + n * 23
        out.append(f'<rect x="{lx}" y="{y}" width="{cell}" height="{cell}" rx="2" fill="{colour}"/>')
        out.append(text(lx + cell + 8, y + cell / 2 + 3.5, f"{label}", 10))
        out.append(text(lx + cell + 150, y + cell / 2 + 3.5, f"{counts[n]}", 9.5, "end"))
    y = ly + 32 + len(BINS) * 23 + 12
    out.append(f'<rect x="{lx}" y="{y}" width="{cell}" height="{cell}" rx="2" fill="{SURFACE}" stroke="{AXIS}" stroke-width="1"/>')
    out.append(f'<path d="M{lx + 5} {y + 5} L{lx + cell - 5} {y + cell - 5} M{lx + cell - 5} {y + 5} L{lx + 5} {y + cell - 5}" stroke="{INK2}" stroke-width="1.4" stroke-linecap="round"/>')
    out.append(text(lx + cell + 8, y + cell / 2 - 2.5, "no median: 5 or more", 10))
    out.append(text(lx + cell + 8, y + cell / 2 + 10, "of 10 runs infeasible", 10))
    out.append(text(lx + cell + 150, y + cell / 2 - 2.5, f"{missing}", 9.5, "end"))
    y += 44
    out.append(f'<rect x="{lx + 0.9}" y="{y + 0.9}" width="{cell - 1.8}" height="{cell - 1.8}" rx="1.5" fill="none" stroke="{INK}" stroke-width="1.8"/>')
    out.append(text(lx + cell + 8, y + cell / 2 - 2.5, "specialist on its own", 10))
    out.append(text(lx + cell + 8, y + cell / 2 + 10, "focus instance", 10))
    out.append(text(lx + cell + 150, ly + 18, "cells", 9.5, "end"))
    save("fig_specialists_heatmap", w, h, out)


def scatter():
    rows = read("solvers.csv")
    size, left, top = 430, 66, 20
    w, h = left + size + 26, top + size + 56
    lo, hi = 0, 40

    def px(v):
        return left + (v - lo) / (hi - lo) * size

    def py(v):
        return top + size - (v - lo) / (hi - lo) * size

    out = []
    for t in (1, 10, 20, 30, 40):
        out.append(f'<line x1="{px(t):.1f}" y1="{top}" x2="{px(t):.1f}" y2="{top + size}" stroke="{GRID}" stroke-width="1"/>')
        out.append(f'<line x1="{left}" y1="{py(t):.1f}" x2="{left + size}" y2="{py(t):.1f}" stroke="{GRID}" stroke-width="1"/>')
        out.append(text(px(t), top + size + 16, t, 10, "middle"))
        out.append(text(left - 8, py(t) + 3.5, t, 10, "end"))
    out.append(f'<line x1="{left}" y1="{top + size}" x2="{left + size}" y2="{top + size}" stroke="{AXIS}" stroke-width="1"/>')
    out.append(f'<line x1="{left}" y1="{top}" x2="{left}" y2="{top + size}" stroke="{AXIS}" stroke-width="1"/>')
    out.append(f'<line x1="{px(lo):.1f}" y1="{py(lo):.1f}" x2="{px(hi):.1f}" y2="{py(hi):.1f}" stroke="{INK2}" stroke-width="1" stroke-dasharray="4 4"/>')
    out.append(text(left + size / 2, top + size + 40, "Mean rank on the 30 public instances (1 = best of the 40 solvers)", 11, "middle", INK))
    out.append(text(0, 0, "Mean rank on the 30 hidden instances", 11, "middle", INK,
                    f'transform="translate(18,{top + size / 2:.1f}) rotate(-90)"'))

    def mark(kind, x, y):
        if kind == "generalist":
            return f'<circle cx="{x:.1f}" cy="{y:.1f}" r="5" fill="{BLUE}" stroke="{SURFACE}" stroke-width="1.5"/>'
        return (f'<rect x="{x - 4.3:.1f}" y="{y - 4.3:.1f}" width="8.6" height="8.6" fill="{ORANGE}" stroke="{SURFACE}" '
                f'stroke-width="1.5" transform="rotate(45 {x:.1f} {y:.1f})"/>')

    pos = {}
    for r in sorted(rows, key=lambda r: r["kind"] == "generalist"):        # generalists drawn on top
        x, y = px(float(r["public_mean_rank"])), py(float(r["hidden_mean_rank"]))
        pos[r["solver"].split("-")[0]] = (x, y)
        out.append(mark(r["kind"], x, y))
    # direct labels for four solvers: (dx, dy, anchor)
    for name, (dx, dy, anchor) in {"g10": (10, 4, "start"), "i22": (10, 12, "start"),
                                   "i15": (-10, -6, "end"), "i02": (2, -11, "middle")}.items():
        x, y = pos[name]
        out.append(text(x + dx, y + dy, name, 10, anchor, INK))
    # legend
    lx, ly = left + 18, top + 22
    n_gen = sum(r["kind"] == "generalist" for r in rows)
    out.append(mark("generalist", lx, ly))
    out.append(text(lx + 14, ly + 3.5, f"Generalists ({n_gen})", 10.5))
    out.append(mark("specialist", lx, ly + 22))
    out.append(text(lx + 14, ly + 25.5, f"Specialists ({len(rows) - n_gen})", 10.5))
    out.append(f'<line x1="{lx - 7}" y1="{ly + 44}" x2="{lx + 7}" y2="{ly + 44}" stroke="{INK2}" stroke-width="1" stroke-dasharray="4 4"/>')
    out.append(text(lx + 14, ly + 47.5, "same mean rank on both sets", 10.5))
    save("fig_public_hidden", w, h, out)


if __name__ == "__main__":
    heatmap()
    scatter()
