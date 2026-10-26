#!/usr/bin/env python3
"""Figure: cost of every version over the session, one small panel per session (E3).

x: minute of the commit. y: gap of the version's median cost (10 seeds) to the best published
result under the competition rules, in %. Whisker: best to worst feasible run. Filled marker: the
session's best version. Values above the y range are drawn at the top edge with their value; a triangle marks a version
with no feasible run, and versions with infeasible runs are listed to the right of the panel title.
Written as plain SVG (no plotting library needed) to results/summary/fig_e3_trajectories.svg, and
as PNG next to it when librsvg and cairo are installed.

usage: plot_e3.py        (after analyze_e3.py)
"""
import collections
import csv
import ctypes
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
SUM = ROOT / "results" / "summary"

COLS, ROWS = 6, 5
PW, PH = 150, 96                # plot area of one panel
GX, GY = 26, 40                 # gaps between panels
ML, MT, MR, MB = 64, 64, 16, 52
X0, X1 = 0, 50                  # minutes
Y0, Y1 = -5, 13                 # gap in %
SERIES, MUTED, INK, INK2, GRID, SURFACE = "#2a78d6", "#8a8984", "#0b0b0b", "#52514e", "#e4e3df", "#ffffff"


def main():
    vers = collections.defaultdict(list)
    for r in csv.DictReader(open(SUM / "e3_versions.csv")):
        vers[r["instance"]].append(r)
    best = {r["instance"]: r["best_version"] for r in csv.DictReader(open(SUM / "e3_sessions.csv"))}
    bk = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/best_under_rules.csv"))}

    W = ML + COLS * PW + (COLS - 1) * GX + MR
    H = MT + ROWS * PH + (ROWS - 1) * GY + MB
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         f'font-family="DejaVu Sans, Arial, sans-serif" font-size="10">',
         f'<rect width="{W}" height="{H}" fill="{SURFACE}"/>',
         f'<text x="{ML}" y="20" font-size="13" fill="{INK}" font-weight="bold">Cost of each committed version over the one-hour session (E3, 10 seeds × 600 s)</text>',
         # key
         f'<circle cx="{ML + 6}" cy="40" r="4" fill="{SURFACE}" stroke="{SERIES}" stroke-width="2"/>'
         f'<text x="{ML + 15}" y="44" fill="{INK2}">median of a version</text>',
         f'<circle cx="{ML + 146}" cy="40" r="4" fill="{SERIES}" stroke="{SERIES}" stroke-width="2"/>'
         f'<text x="{ML + 155}" y="44" fill="{INK2}">best version of the session</text>',
         f'<line x1="{ML + 316}" y1="34" x2="{ML + 316}" y2="46" stroke="{SERIES}" stroke-opacity="0.45" stroke-width="2"/>'
         f'<text x="{ML + 324}" y="44" fill="{INK2}">best to worst feasible run</text>',
         f'<line x1="{ML + 476}" y1="40" x2="{ML + 496}" y2="40" stroke="{MUTED}" stroke-width="1" stroke-dasharray="3 3"/>'
         f'<text x="{ML + 502}" y="44" fill="{INK2}">best published result under the rules (0 %)</text>']

    for k, inst in enumerate(sorted(vers)):
        cx, cy = ML + (k % COLS) * (PW + GX), MT + (k // COLS) * (PH + GY)
        X = lambda m: cx + (m - X0) / (X1 - X0) * PW
        Y = lambda g: cy + (Y1 - min(max(g, Y0), Y1)) / (Y1 - Y0) * PH
        s.append(f'<text x="{cx}" y="{cy - 6}" fill="{INK}" font-weight="bold">{inst}</text>')
        for g in (-5, 0, 5, 10):
            s.append(f'<line x1="{cx}" y1="{Y(g):.1f}" x2="{cx + PW}" y2="{Y(g):.1f}" stroke="{MUTED if g == 0 else GRID}" '
                     f'stroke-width="1"{" stroke-dasharray=\"3 3\"" if g == 0 else ""}/>')
            if k % COLS == 0:
                s.append(f'<text x="{cx - 6}" y="{Y(g) + 3:.1f}" text-anchor="end" fill="{INK2}">{g:+d}</text>')
        for m in (0, 20, 40):
            if k // COLS == ROWS - 1:
                s.append(f'<text x="{X(m):.1f}" y="{cy + PH + 14}" text-anchor="middle" fill="{INK2}">{m}</text>')
        pts, notes = [], []
        for r in vers[inst]:
            m = float(r["minute"])
            if r["median"] == "":
                s.append(f'<path d="M{X(m) - 4:.1f},{cy + 10} L{X(m) + 4:.1f},{cy + 10} L{X(m):.1f},{cy + 3} Z" fill="{SURFACE}" stroke="{INK2}" stroke-width="1.5"/>')
                notes.append(f"{r['version']}: 0/10 feasible")
                continue
            g, lo, hi = (100 * (float(r[c]) - bk[inst]) / bk[inst] for c in ("median", "min", "max"))
            s.append(f'<line x1="{X(m):.1f}" y1="{Y(lo):.1f}" x2="{X(m):.1f}" y2="{Y(hi):.1f}" stroke="{SERIES}" stroke-opacity="0.45" stroke-width="2"/>')
            pts.append((m, g, r))
        if pts:
            s.append(f'<polyline points="{" ".join(f"{X(m):.1f},{Y(g):.1f}" for m, g, _ in pts)}" fill="none" stroke="{SERIES}" stroke-width="2"/>')
        for m, g, r in pts:
            fill = SERIES if r["version"] == best[inst] else SURFACE
            s.append(f'<circle cx="{X(m):.1f}" cy="{Y(g):.1f}" r="4" fill="{fill}" stroke="{SERIES}" stroke-width="2"/>')
            if g > Y1:
                s.append(f'<text x="{X(m) + 6:.1f}" y="{Y(g) + 9:.1f}" fill="{INK2}" font-size="8">{g:+.1f} %</text>')
            if r["feasible"] != "10":
                notes.append(f"{r['version']}: {r['feasible']}/10 feasible")
        for j, note in enumerate(notes):
            s.append(f'<text x="{cx + PW}" y="{cy - 6 - 10 * j}" text-anchor="end" fill="{INK2}" font-size="8">{note}</text>')
    s.append("")
    s.append(f'<text x="{ML + (COLS * PW + (COLS - 1) * GX) / 2}" y="{H - 14}" text-anchor="middle" fill="{INK}">minute of the commit</text>')
    s.append(f'<text transform="translate(16,{MT + (ROWS * PH + (ROWS - 1) * GY) / 2}) rotate(-90)" text-anchor="middle" fill="{INK}">'
             f'gap of the median to the best result under the rules (%)</text>')
    s.append("</svg>")
    (SUM / "fig_e3_trajectories.svg").write_text("\n".join(s) + "\n")
    print(SUM / "fig_e3_trajectories.svg")
    render_png(SUM / "fig_e3_trajectories.svg", SUM / "fig_e3_trajectories.png", W, H)


def render_png(svg, png, w, h, scale=1.5):
    """Rasterize with the system's librsvg and cairo; skipped if they are missing."""
    try:
        rsvg, cairo = ctypes.CDLL("librsvg-2.so.2"), ctypes.CDLL("libcairo.so.2")
    except OSError:
        return
    vp, cp = ctypes.c_void_p, ctypes.c_char_p
    rsvg.rsvg_handle_new_from_file.restype, rsvg.rsvg_handle_new_from_file.argtypes = vp, [cp, vp]
    rsvg.rsvg_handle_render_cairo.argtypes = [vp, vp]
    cairo.cairo_image_surface_create.restype = vp
    cairo.cairo_create.restype, cairo.cairo_create.argtypes = vp, [vp]
    cairo.cairo_scale.argtypes = [vp, ctypes.c_double, ctypes.c_double]
    cairo.cairo_surface_write_to_png.argtypes = [vp, cp]
    handle = rsvg.rsvg_handle_new_from_file(str(svg).encode(), None)
    surface = cairo.cairo_image_surface_create(0, int(w * scale), int(h * scale))
    cr = cairo.cairo_create(surface)
    cairo.cairo_scale(cr, scale, scale)
    rsvg.rsvg_handle_render_cairo(handle, cr)
    cairo.cairo_surface_write_to_png(surface, str(png).encode())
    print(png)


if __name__ == "__main__":
    main()
