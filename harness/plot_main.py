#!/usr/bin/env python3
"""The figures of the main experiment.

fig_commit_times: when the 30 specialist sessions committed, on an axis from 0 to 60 minutes.
fig_own_rank: rank of each specialist on its own focus instance among the 30 specialists, with the
  level expected by chance and the observed mean.
fig_public_hidden: mean rank among the 40 solvers on the public instances (x) against the hidden
  instances (y), one point per solver, generalists and specialists marked.
fig_hidden_gap: mean gap to the best known score on the hidden instances, one mark per solver, with
  the five IHTC-2024 finalists from their published runs. The finalists' gaps follow the definition
  used for the solvers (median of 10 runs per instance, mean over the 30 instances) and are also
  written to finalists_hidden_gap.csv. They are descriptive and were not part of the planned analysis.
fig_places: place of each solver among six when it joins the five finalists alone.
fig_specialists_heatmap (appendix): the 30 specialists (rows) on the 30 public instances (columns).
  Colour: gap of the median cost of 10 runs to the best known score, in bins. A cell with a dark
  frame is a specialist on its own focus instance. A cross marks a pair without a median (5 or
  more of the 10 runs infeasible).

Input: results/main/summary/*.csv (from analyze_main.py), solver_versions/versions.csv,
sessions/iNN/session.json, baselines/finalists_results.csv and baselines/upper_bounds_20261029.csv.
Output: SVG files in results/main/summary/, written as plain SVG (no plotting library), and PNG
and PDF files next to them when librsvg and cairo are installed. All figures except the heat map
are drawn at their printed size: one unit is one point, and W is the text width of the paper.

usage: plot_main.py        (after analyze_main.py)
"""
import collections
import csv
import ctypes
import datetime
import json
import pathlib
import statistics
import sys


ROOT = pathlib.Path(__file__).resolve().parent.parent
SUM = ROOT / "results" / "main" / "summary"

INK, INK2, GRID, AXIS, SURFACE = "#191919", "#666666", "#e7e7e7", "#c2c2c2", "#ffffff"
BLUE, ORANGE = "#257de0", "#f47230"                     # categorical slots 1 and 2
W = 372                                                 # text width of the paper in points
BEST_KNOWN = ROOT / "baselines" / "upper_bounds_20261029.csv"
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


def render_pdf(svg, pdf, w, h):
    """Vector PDF of an SVG file with the system's librsvg and cairo; skipped if they are missing."""
    try:
        rsvg, cairo = ctypes.CDLL("librsvg-2.so.2"), ctypes.CDLL("libcairo.so.2")
    except OSError:
        return
    vp, cp, dbl = ctypes.c_void_p, ctypes.c_char_p, ctypes.c_double
    rsvg.rsvg_handle_new_from_file.restype, rsvg.rsvg_handle_new_from_file.argtypes = vp, [cp, vp]
    rsvg.rsvg_handle_render_cairo.argtypes = [vp, vp]
    cairo.cairo_pdf_surface_create.restype, cairo.cairo_pdf_surface_create.argtypes = vp, [cp, dbl, dbl]
    cairo.cairo_create.restype, cairo.cairo_create.argtypes = vp, [vp]
    for fn in (cairo.cairo_show_page, cairo.cairo_destroy, cairo.cairo_surface_finish, cairo.cairo_surface_destroy):
        fn.argtypes = [vp]
    handle = rsvg.rsvg_handle_new_from_file(str(svg).encode(), None)
    surface = cairo.cairo_pdf_surface_create(str(pdf).encode(), w, h)
    cr = cairo.cairo_create(surface)
    rsvg.rsvg_handle_render_cairo(handle, cr)
    cairo.cairo_show_page(cr)
    cairo.cairo_destroy(cr)
    cairo.cairo_surface_finish(surface)
    cairo.cairo_surface_destroy(surface)
    print(pdf)


def save(name, w, h, body):
    svg = SUM / f"{name}.svg"
    svg.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" {FONT}>\n'
                   f'<rect width="{w}" height="{h}" fill="{SURFACE}"/>\n' + "\n".join(body) + "\n</svg>\n")
    print(svg)
    render_png(svg, SUM / f"{name}.png", w, h, scale=3)
    render_pdf(svg, SUM / f"{name}.pdf", w, h)


def heatmap():
    """30 specialists by 30 public instances, upright at the text width of the paper, with the legend below the grid."""
    rows = read("specialists_public_gap.csv")
    insts = [k for k in rows[0] if k != "solver"]
    left, top = 36, 26
    pitch = (W - left - 2) / len(insts)
    cell = pitch - 1
    grid = pitch * len(insts)

    def cross(x, y):
        a, b = cell * 0.3, cell * 0.7
        return (f'<rect x="{x:.1f}" y="{y:.1f}" width="{cell:.1f}" height="{cell:.1f}" rx="1.2" fill="{SURFACE}" stroke="{AXIS}" stroke-width="0.7"/>'
                f'<path d="M{x + a:.1f} {y + a:.1f} L{x + b:.1f} {y + b:.1f} M{x + b:.1f} {y + a:.1f} L{x + a:.1f} {y + b:.1f}" '
                f'stroke="{INK2}" stroke-width="0.9" stroke-linecap="round"/>')

    def frame(x, y):
        return (f'<rect x="{x + 0.6:.1f}" y="{y + 0.6:.1f}" width="{cell - 1.2:.1f}" height="{cell - 1.2:.1f}" rx="1" fill="none" '
                f'stroke="{INK}" stroke-width="1.2"/>')

    out = [text(left + grid / 2, 9, "Public instance", 9, "middle", INK),
           text(0, 0, "Specialist (focus instance of its session)", 9, "middle", INK,
                f'transform="translate(8,{top + grid / 2:.1f}) rotate(-90)"')]
    for k, i in enumerate(insts):
        out.append(text(left + k * pitch + cell / 2, top - 4, i[1:], 6.5, "middle"))
    counts = [0] * len(BINS)
    missing = 0
    for r, row in enumerate(rows):
        focus = row["solver"].split("-")[0]
        y = top + r * pitch
        out.append(text(left - 4, y + cell / 2 + 2.4, focus, 6.5, "end"))
        for k, i in enumerate(insts):
            x = left + k * pitch
            if row[i] == "":
                missing += 1
                out.append(cross(x, y))
            else:
                g = float(row[i])
                b = next(n for n, (lo, hi, _, _) in enumerate(BINS) if lo <= g < hi)
                counts[b] += 1
                out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{cell:.1f}" height="{cell:.1f}" rx="1.2" fill="{BINS[b][2]}"/>')
            if i == focus:
                out.append(frame(x, y))
    # legend below the grid: the seven gap classes with their number of cells, then the two special marks
    lx, ly = 12, top + grid + 14
    out.append(text(lx, ly, "Gap to the best known score (%), with the number of cells in each class", 8, fill=INK))
    slot = (W - lx - 2) / len(BINS)
    for n, (_, _, colour, label) in enumerate(BINS):
        x = lx + n * slot
        out.append(f'<rect x="{x:.1f}" y="{ly + 7:.1f}" width="{cell:.1f}" height="{cell:.1f}" rx="1.2" fill="{colour}"/>')
        out.append(text(x + cell + 3, ly + 13, label, 7))
        out.append(text(x + cell + 3, ly + 22, f"{counts[n]} cells", 6.5))
    y = ly + 31
    out.append(cross(lx, y))
    out.append(text(lx + cell + 3, y + cell / 2 + 2.5, f"no median, as 5 or more of the 10 runs are infeasible ({missing} cells)", 7))
    y += cell + 4
    out.append(frame(lx, y))
    out.append(text(lx + cell + 3, y + cell / 2 + 2.5, "specialist on its own focus instance", 7))
    save("fig_specialists_heatmap", W, int(y + cell + 6), out)


def mark(kind, x, y, r=4):
    """Generalists are blue circles, specialists orange diamonds, finalists grey squares; each has a white ring."""
    if kind == "generalist":
        return f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{BLUE}" stroke="{SURFACE}" stroke-width="1"/>'
    if kind == "specialist":
        a = r * 0.86
        return (f'<rect x="{x - a:.1f}" y="{y - a:.1f}" width="{2 * a:.1f}" height="{2 * a:.1f}" fill="{ORANGE}" stroke="{SURFACE}" '
                f'stroke-width="1" transform="rotate(45 {x:.1f} {y:.1f})"/>')
    a = r * 0.9
    return f'<rect x="{x - a:.1f}" y="{y - a:.1f}" width="{2 * a:.1f}" height="{2 * a:.1f}" fill="{INK2}" stroke="{SURFACE}" stroke-width="1"/>'


def line(x1, y1, x2, y2, stroke=AXIS, width=1, dash=""):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{stroke}" stroke-width="{width}"{d}/>'


def swarm(xs, pitch):
    """Level (0, 1, ...) of each mark so that marks closer than `pitch` do not overlap; lowest free level first."""
    placed, levels = [], [0] * len(xs)
    for k in sorted(range(len(xs)), key=lambda k: xs[k]):
        lv = 0
        while any(l == lv and abs(xs[k] - x) < pitch for x, l in placed):
            lv += 1
        placed.append((xs[k], lv))
        levels[k] = lv
    return levels


def avg_ranks(values):
    """Ranks from the lowest value, ties get the average rank; None (no median) shares the last ranks."""
    key = [float("inf") if v is None else v for v in values]
    order = sorted(range(len(key)), key=lambda k: key[k])
    ranks, a = [0.0] * len(key), 0
    while a < len(order):
        b = a
        while b + 1 < len(order) and key[order[b + 1]] == key[order[a]]:
            b += 1
        for k in order[a:b + 1]:
            ranks[k] = (a + b) / 2 + 1
        a = b + 1
    return ranks


def commit_times():
    """One lane per specialist session: a line until the session ended and a dot for every commit."""
    with open(ROOT / "solver_versions" / "versions.csv", newline="") as f:
        versions = list(csv.DictReader(f))
    sessions = sorted({r["instance"] for r in versions})
    commits, length = collections.defaultdict(list), {}
    for s in sessions:
        rec = json.loads((ROOT / "sessions" / s / "session.json").read_text())
        length[s] = (rec["stop_unix"] - rec["start_unix"]) / 60
        for r in versions:
            if r["instance"] == s:     # commit times are local times, as recorded
                t = datetime.datetime.strptime(r["commit_time"], "%Y-%m-%d %H:%M:%S").timestamp()
                commits[s].append((t - rec["start_unix"]) / 60)
    first = [min(c) for c in commits.values()]
    left, right, top, pitch = 38, 12, 34, 7.6
    plot_w, h = W - left - right, int(top + pitch * len(sessions) + 34)
    px = lambda m: left + m / 60 * plot_w
    base = top + pitch * len(sessions)
    out = []
    for t in range(0, 61, 10):
        out.append(line(px(t), top - 4, px(t), base, GRID))
        out.append(text(px(t), base + 12, t, 8, "middle"))
    out.append(line(px(60), top - 4, px(60), base, INK2, 1, "3 3"))
    out.append(text(px(60), top - 14, "time limit", 8, "end", INK2))
    for k, s in enumerate(sessions):
        y = top + pitch * k + pitch / 2
        if k == 0 or (k + 1) % 5 == 0:
            out.append(text(left - 6, y + 2.8, s, 8, "end"))
        out.append(line(px(0), y, px(length[s]), y, AXIS))
        out.append(line(px(length[s]), y - 2.5, px(length[s]), y + 2.5, INK2))
        # the first commit of a session in the second colour, drawn last so that it stays on top
        for m in sorted(commits[s], reverse=True):
            colour = ORANGE if m == min(commits[s]) else BLUE
            out.append(f'<circle cx="{px(m):.1f}" cy="{y:.1f}" r="2.3" fill="{colour}" stroke="{SURFACE}" stroke-width="0.7"/>')
    # two brackets above the plot: the first commits and the ends of the sessions
    for lo, hi, label, anchor in ((min(first), max(first), f"first commit: {min(first):.1f} to {max(first):.1f} min", "start"),
                                  (min(length.values()), max(length.values()),
                                   f"end of the session: {min(length.values()):.1f} to {max(length.values()):.1f} min", "end")):
        y = top - 9
        colour = ORANGE if anchor == "start" else INK      # the bracket of the first commits matches their dots
        out.append(f'<path d="M{px(lo):.1f} {y + 3} V{y} H{px(hi):.1f} V{y + 3}" fill="none" stroke="{colour}" stroke-width="1"/>')
        out.append(text(px(lo) - 1 if anchor == "start" else px(hi) + 1, y - 5, label, 8, anchor, INK))
    out.append(text(left + plot_w / 2, base + 27, "Minutes since the start of the session", 9, "middle", INK))
    out.append(text(0, 0, "Specialist session", 9, "middle", INK, f'transform="translate(8,{(top + base) / 2:.1f}) rotate(-90)"'))
    save("fig_commit_times", W, h, out)
    print(f"  {len(sessions)} sessions, {sum(len(c) for c in commits.values())} commits, first commit median {statistics.median(first):.1f} min")


def specialist_commits():
    """Minutes since the start of the session of every commit, per specialist session, in order."""
    with open(ROOT / "solver_versions" / "versions.csv", newline="") as f:
        versions = list(csv.DictReader(f))
    commits = {}
    for s in sorted({r["instance"] for r in versions}):
        start = json.loads((ROOT / "sessions" / s / "session.json").read_text())["start_unix"]
        commits[s] = sorted((datetime.datetime.strptime(r["commit_time"], "%Y-%m-%d %H:%M:%S").timestamp() - start) / 60
                            for r in versions if r["instance"] == s)
    return commits


def commit_mean():
    """One row per commit number: the mean minute of that commit, its earliest and latest time, and how many sessions have it."""
    commits = specialist_commits()
    most = max(len(c) for c in commits.values())
    left, right, top, pitch = 62, 44, 8, 13
    plot_w, base = W - left - right, top + pitch * most
    px = lambda m: left + m / 60 * plot_w
    out = []
    for t in range(0, 61, 10):
        out.append(line(px(t), top, px(t), base, GRID))
        out.append(text(px(t), base + 12, t, 8, "middle"))
    for n in range(most):
        times = [c[n] for c in commits.values() if len(c) > n]
        y = top + pitch * n + pitch / 2
        label = ["1st", "2nd", "3rd"][n] if n < 3 else f"{n + 1}th"
        out.append(text(left - 8, y + 2.8, f"{label} commit", 8, "end", INK))
        out.append(line(px(min(times)), y, px(max(times)), y, AXIS, 2))
        out.append(f'<circle cx="{px(statistics.mean(times)):.1f}" cy="{y:.1f}" r="3.2" fill="{ORANGE}" '
                   f'stroke="{SURFACE}" stroke-width="0.8"/>')
        out.append(text(W - right + 8, y + 2.8, f"{len(times)}", 8, "start"))
    out.append(text(W - right + 8, top - 1, "sessions", 7.5, "start"))
    out.append(text(left + plot_w / 2, base + 27, "Minutes since the start of the session", 9, "middle", INK))
    save("fig_commit_mean", W, int(base + 34), out)
    for n in range(most):
        times = [c[n] for c in commits.values() if len(c) > n]
        print(f"  commit {n + 1}: {len(times)} sessions, mean {statistics.mean(times):.1f}, {min(times):.1f} to {max(times):.1f} min")


def session_columns(left, right, gap=10):
    """x position of one column per session: the 30 specialist sessions, a gap, the 10 generalist sessions."""
    spec = [f"i{k:02d}" for k in range(1, 31)]
    gen = [f"g{k:02d}" for k in range(1, 11)]
    step = (W - left - right - gap) / (len(spec) + len(gen))
    x = {s: left + step * k + step / 2 for k, s in enumerate(spec)}
    x.update({g: left + step * (len(spec) + k) + gap + step / 2 for k, g in enumerate(gen)})
    return spec, gen, step, x


def column_labels(out, spec, gen, x, base):
    """Names under every fifth column and the two group titles."""
    for names in (spec, gen):
        for k, s in enumerate(names):
            if k == 0 or (k + 1) % 5 == 0:
                out.append(text(x[s], base + 11, s, 8, "middle"))
    out.append(text((x[spec[0]] + x[spec[-1]]) / 2, base + 26, "Specialist sessions", 9, "middle", INK))
    out.append(text((x[gen[0]] + x[gen[-1]]) / 2, base + 26, "Generalist sessions", 9, "middle", INK))


def commit_counts():
    """One bar per development session: its number of commits. Specialists orange, generalists blue."""
    with open(ROOT / "config" / "solver_versions.csv", newline="") as f:
        count = collections.Counter(r["session"] for r in csv.DictReader(f))
    left, right, top = 30, 4, 12
    spec, gen, step, x = session_columns(left, right)
    top_value = 16
    unit = 6.2
    base = top + unit * top_value
    out = []
    for v in (0, 5, 10, 15):
        out.append(line(left - 3, base - unit * v, W - right, base - unit * v, GRID if v else AXIS))
        out.append(text(left - 7, base - unit * v + 2.8, v, 8, "end"))
    for names, colour in ((spec, ORANGE), (gen, BLUE)):
        for s in names:
            n = count[s]
            out.append(f'<rect x="{x[s] - step * 0.36:.1f}" y="{base - unit * n:.1f}" width="{step * 0.72:.1f}" height="{unit * n:.1f}" fill="{colour}"/>')
            out.append(text(x[s], base - unit * n - 2.5, n, 5.8, "middle", INK))
    column_labels(out, spec, gen, x, base)
    out.append(text(0, 0, "Commits", 9, "middle", INK, f'transform="translate(8,{(top + base) / 2:.1f}) rotate(-90)"'))
    save("fig_commit_counts", W, int(base + 33), out)
    for names, label in ((spec, "specialist"), (gen, "generalist")):
        c = [count[s] for s in names]
        print(f"  commits per {label} session: {min(c)} to {max(c)}, median {statistics.median(c)}, total {sum(c)}")


def code_lines():
    """One column per solver: the number of source lines of its first and of its last committed version."""
    first, last = {}, {}
    for name in ("version_features.csv", "generalist_version_features.csv"):
        with open(ROOT / "results" / "analysis" / name, newline="") as f:
            for r in csv.DictReader(f):                     # the rows of a session are in the order of its versions
                first.setdefault(r["instance"], int(r["lines"]))
                last[r["instance"]] = int(r["lines"])
    left, right, top = 34, 4, 22
    spec, gen, step, x = session_columns(left, right)
    unit = 0.13                                              # points per line
    base = top + unit * 1000
    py = lambda v: base - unit * v
    out = []
    for v in (0, 250, 500, 750, 1000):
        out.append(line(left - 3, py(v), W - right, py(v), GRID if v else AXIS))
        out.append(text(left - 7, py(v) + 2.8, v, 8, "end"))
    for names, colour in ((spec, ORANGE), (gen, BLUE)):
        for s in names:
            out.append(line(x[s], py(first[s]), x[s], py(last[s]), colour, 1.6))
            out.append(f'<circle cx="{x[s]:.1f}" cy="{py(first[s]):.1f}" r="2.2" fill="{SURFACE}" stroke="{colour}" stroke-width="1.2"/>')
            out.append(f'<circle cx="{x[s]:.1f}" cy="{py(last[s]):.1f}" r="2.4" fill="{colour}"/>')
    # key: an open mark for the first version, a filled mark for the last
    kx = left + 2
    out.append(f'<circle cx="{kx + 3:.1f}" cy="9" r="2.2" fill="{SURFACE}" stroke="{INK2}" stroke-width="1.2"/>')
    out.append(text(kx + 9, 12, "first version", 8))
    out.append(f'<circle cx="{kx + 72:.1f}" cy="9" r="2.4" fill="{INK2}"/>')
    out.append(text(kx + 78, 12, "last version", 8))
    column_labels(out, spec, gen, x, base)
    out.append(text(0, 0, "Lines of source code", 9, "middle", INK, f'transform="translate(8,{(top + base) / 2:.1f}) rotate(-90)"'))
    save("fig_code_lines", W, int(base + 33), out)
    for names, label in ((spec, "specialists"), (gen, "generalists")):
        a, b = [first[s] for s in names], [last[s] for s in names]
        g = [last[s] - first[s] for s in names]
        print(f"  {label}: first {min(a)} to {max(a)} (median {statistics.median(a)}), last {min(b)} to {max(b)} (median {statistics.median(b)}), "
              f"growth {min(g)} to {max(g)} (median {statistics.median(g)})")


def own_rank():
    """Each specialist on its own focus instance: its rank among the 30 specialists by median cost."""
    rows = [r for r in read("solver_instance.csv") if r["kind"] == "specialist" and r["set"] == "public"]
    spec = sorted({r["solver"] for r in rows})
    med = {(r["solver"], r["instance"]): float(r["cost_median"]) if r["cost_median"] else None for r in rows}
    own = {}
    for s in spec:
        i = s.split("-")[0]
        own[i] = dict(zip(spec, avg_ranks([med[(t, i)] for t in spec])))[s]
    mean, chance = statistics.mean(own.values()), (len(spec) + 1) / 2
    left, right, r, step = 14, 14, 3.8, 9.4
    px = lambda v: left + (v - 1) / (len(spec) - 1) * (W - left - right)
    names = sorted(own)
    levels = swarm([px(own[i]) for i in names], 2 * r + 1.6)
    top = 30
    base = top + step * (max(levels) + 1) + 4
    h = int(base + 36)
    out = [line(left - 6, base, W - right + 6, base, AXIS)]
    for t in (1, 5, 10, 15, 20, 25, 30):
        out.append(line(px(t), base, px(t), base + 3, AXIS))
        out.append(text(px(t), base + 13, t, 8, "middle"))
    out.append(line(px(chance), top - 8, px(chance), base, INK2, 1, "3 3"))
    out.append(text(px(chance) + 4, top - 14, f"expected by chance: {chance:.1f}", 8, "start", INK2))
    out.append(line(px(mean), top - 8, px(mean), base, INK, 1.2))
    out.append(text(px(mean) - 4, top - 14, f"observed mean: {mean:.1f}", 8, "end", INK))
    for i, lv in zip(names, levels):
        out.append(mark("specialist", px(own[i]), base - 6 - lv * step, r))
    out.append(text(W / 2, base + 29, "Rank of a specialist on its own focus instance (1 = best of the 30 specialists)", 9, "middle", INK))
    save("fig_own_rank", W, h, out)
    print(f"  mean rank {mean:.2f}, first places {sum(v == 1 for v in own.values())}")


def own_rank_bars():
    """One bar per specialist: its rank among the 30 specialists on its own focus instance, with the value above the bar."""
    rows = [r for r in read("solver_instance.csv") if r["kind"] == "specialist" and r["set"] == "public"]
    spec = sorted({r["solver"] for r in rows})
    med = {(r["solver"], r["instance"]): float(r["cost_median"]) if r["cost_median"] else None for r in rows}
    own = {}
    for s in spec:
        i = s.split("-")[0]
        own[i] = dict(zip(spec, avg_ranks([med[(t, i)] for t in spec])))[s]
    mean, chance = statistics.mean(own.values()), (len(spec) + 1) / 2
    names = sorted(own)
    left, right, top, unit = 30, 70, 10, 3.3
    step = (W - left - right) / len(names)
    base = top + unit * len(spec)
    py = lambda v: base - unit * v
    out = []
    for v in (0, 10, 20, 30):
        out.append(line(left - 3, py(v), W - right, py(v), GRID if v else AXIS))
        if v:
            out.append(text(left - 7, py(v) + 2.8, v, 8, "end"))
    # the two reference levels are drawn first, so that the bars and their values stay on top
    out.append(line(left - 3, py(chance), W - right + 4, py(chance), INK2, 1, "3 3"))
    out.append(text(W - right + 7, py(chance) + 2.8, f"by chance: {chance:g}", 7.5, "start", INK2))
    out.append(line(left - 3, py(mean), W - right + 4, py(mean), INK, 1.2))
    out.append(text(W - right + 7, py(mean) + 2.8, f"mean: {mean:.1f}", 7.5, "start", INK))
    centre = lambda k: left + step * k + step / 2
    for k, i in enumerate(names):          # a clear patch behind each value, so that a reference line does not cross it
        label = f"{own[i]:g}"
        out.append(f'<rect x="{centre(k) - len(label) * 1.9 - 0.8:.1f}" y="{py(own[i]) - 8.2:.1f}" width="{len(label) * 3.8 + 1.6:.1f}" height="7.2" fill="{SURFACE}"/>')
    for k, i in enumerate(names):
        v, x = own[i], centre(k)
        out.append(f'<rect x="{x - step * 0.36:.1f}" y="{py(v):.1f}" width="{step * 0.72:.1f}" height="{unit * v:.1f}" fill="{ORANGE}"/>')
        out.append(text(x, py(v) - 2.5, f"{v:g}", 6, "middle", INK))
        if k == 0 or (k + 1) % 5 == 0:
            out.append(text(x, base + 11, i, 8, "middle"))
    out.append(text(left + (W - left - right) / 2, base + 26, "Specialist, by its focus instance", 9, "middle", INK))
    out.append(text(0, 0, "Rank on own instance", 9, "middle", INK, f'transform="translate(8,{(top + base) / 2:.1f}) rotate(-90)"'))
    save("fig_own_rank_bars", W, int(base + 33), out)
    print(f"  own rank: mean {mean:.2f}, first places {sum(v == 1 for v in own.values())}, better than chance {sum(v < chance for v in own.values())}")


def scatter():
    rows = read("solvers.csv")
    size, left, top = 250, 40, 8
    w, h = left + size + 12, top + size + 36
    lo, hi = 0, 40
    px = lambda v: left + (v - lo) / (hi - lo) * size
    py = lambda v: top + size - (v - lo) / (hi - lo) * size
    out = []
    for t in (1, 10, 20, 30, 40):
        out.append(line(px(t), top, px(t), top + size, GRID))
        out.append(line(left, py(t), left + size, py(t), GRID))
        out.append(text(px(t), top + size + 12, t, 8, "middle"))
        out.append(text(left - 6, py(t) + 2.8, t, 8, "end"))
    out.append(line(left, top + size, left + size, top + size))
    out.append(line(left, top, left, top + size))
    out.append(line(px(lo), py(lo), px(hi), py(hi), INK2, 1, "3 3"))
    out.append(text(left + size / 2, top + size + 28, "Mean rank on the 30 public instances (1 = best of 40)", 9, "middle", INK))
    out.append(text(0, 0, "Mean rank on the 30 hidden instances", 9, "middle", INK,
                    f'transform="translate(10,{top + size / 2:.1f}) rotate(-90)"'))
    pos = {}
    for r in sorted(rows, key=lambda r: r["kind"] == "generalist"):        # generalists drawn on top
        x, y = px(float(r["public_mean_rank"])), py(float(r["hidden_mean_rank"]))
        pos[r["solver"].split("-")[0]] = (x, y)
        out.append(mark(r["kind"], x, y, 3.4))
    for name, (dx, dy, anchor) in {"g10": (7, 3, "start"), "i22": (7, 8, "start"),
                                   "i15": (-7, -2, "end"), "i02": (0, -7, "middle")}.items():   # four direct labels
        x, y = pos[name]
        out.append(text(x + dx, y + dy, name, 8, anchor, INK))
    lx, ly = left + 14, top + 14
    n_gen = sum(r["kind"] == "generalist" for r in rows)
    out.append(mark("generalist", lx, ly, 3.4))
    out.append(text(lx + 10, ly + 2.8, f"Generalists ({n_gen})", 8.5))
    out.append(mark("specialist", lx, ly + 15, 3.4))
    out.append(text(lx + 10, ly + 17.8, f"Specialists ({len(rows) - n_gen})", 8.5))
    out.append(line(lx - 5, ly + 30, lx + 5, ly + 30, INK2, 1, "3 3"))
    out.append(text(lx + 10, ly + 32.8, "same mean rank on both sets", 8.5))
    save("fig_public_hidden", w, h, out)


def finalists_gap():
    """Mean gap of each finalist on the hidden instances, by the definition used for the solvers."""
    with open(BEST_KNOWN, newline="") as f:
        best = {r["instance"]: int(r["cost"]) for r in csv.DictReader(f)}
    runs = collections.defaultdict(list)
    with open(ROOT / "baselines" / "finalists_results.csv", newline="") as f:
        for r in csv.DictReader(f):
            runs[(r["Institution"], r["Instance"].replace(".json", ""))].append(float(r["cost"]) if int(r["violations"]) == 0 else float("inf"))
    gaps = collections.defaultdict(list)
    for (team, inst), costs in runs.items():
        assert len(costs) == 10, (team, inst)
        m = statistics.median(costs)
        assert m < float("inf"), f"{team} has no median on {inst}"       # would need the rule for missing medians
        gaps[team].append(100 * (m - best[inst]) / best[inst])
    assert all(len(g) == 30 for g in gaps.values())
    out = {t: statistics.mean(g) for t, g in gaps.items()}
    with open(SUM / "finalists_hidden_gap.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["finalist", "hidden_mean_gap_pct", "hidden_median_gap_pct", "hidden_max_gap_pct"])
        for t in sorted(out, key=out.get):
            w.writerow([t, f"{out[t]:.3f}", f"{statistics.median(gaps[t]):.3f}", f"{max(gaps[t]):.3f}"])
    print(SUM / "finalists_hidden_gap.csv")
    return out


def hidden_gap():
    """Three lanes on one axis: finalists, specialists, generalists. Marks beyond the axis are drawn after a break."""
    rows = read("solvers.csv")
    fin = finalists_gap()
    groups = [("Finalists", "finalist", sorted(fin.items(), key=lambda kv: kv[1])),
              ("Specialists", "specialist", [(r["solver"].split("-")[0], float(r["hidden_mean_gap_pct"])) for r in rows if r["kind"] == "specialist"]),
              ("Generalists", "generalist", [(r["solver"].split("-")[0], float(r["hidden_mean_gap_pct"])) for r in rows if r["kind"] == "generalist"])]
    assert all(int(r["hidden_instances_without_gap"]) == 0 for r in rows)
    lo, hi, left, right, r, step = -1.5, 8.0, 76, 66, 3.8, 8.6
    plot_w = W - left - right
    px = lambda v: left + (v - lo) / (hi - lo) * plot_w
    off_x = W - 30                                               # where marks beyond the axis are drawn
    top, out, y = 30, [], 30
    lanes = []
    for title, kind, items in groups:
        inside = [(n, v) for n, v in items if v <= hi]
        levels = swarm([px(v) for _, v in inside], 2 * r + 1.4)
        height = step * (max(levels) + 1) + (22 if kind == "finalist" else 12)
        lanes.append((title, kind, items, inside, levels, y, height))
        y += height
    base = y
    for t in range(-1, 9):
        out.append(line(px(t), top - 6, px(t), base, GRID))
        out.append(text(px(t), base + 12, str(t).replace("-", "\u2212"), 8, "middle"))
    out.append(line(px(0), top - 6, px(0), base, INK, 1.2))
    out.append(text(px(0) + 4, top - 12, "best known score", 8, "start", INK))
    out.append(text(px(0) - 4, top - 12, "better", 8, "end", INK2))
    out.append(line(left, base, left + plot_w, base))
    out.append(text(off_x, base + 12, "above 8", 8, "middle"))
    out.append(line(off_x - 14, base, off_x + 14, base))
    for title, kind, items, inside, levels, y0, height in lanes:
        yb = y0 + height - 8                                     # centre of the lowest level of marks
        if y0 > top:
            out.append(line(4, y0, W - 4, y0, GRID))
        out.append(text(4, yb + 3, f"{title} ({len(items)})", 8.5, "start", INK))
        for (n, v), lv in zip(inside, levels):
            out.append(mark(kind, px(v), yb - lv * step, r))
            if kind == "finalist":
                out.append(text(px(v), yb - 9, n, 8, "middle"))
        for k, (n, v) in enumerate([(n, v) for n, v in items if v > hi]):
            out.append(mark(kind, off_x, yb - k * 2 * step, r))
            out.append(text(off_x, yb - k * 2 * step - 9, f"{n}: {v:.1f}", 8, "middle"))
    out.append(text(left + plot_w / 2, base + 27, "Mean gap to the best known score on the 30 hidden instances (%)", 9, "middle", INK))
    save("fig_hidden_gap", W, int(base + 34), out)


def places():
    """One row per place among the six; one mark per solver that would take that place."""
    rows = read("solvers.csv")
    left, top, pitch, step, r = 52, 26, 15, 9.6, 3.8
    out = []
    lx = left
    for kind, label in (("generalist", "Generalists"), ("specialist", "Specialists")):
        n = sum(x["kind"] == kind for x in rows)
        out.append(mark(kind, lx + 4, 9, r))
        out.append(text(lx + 12, 12, f"{label} ({n})", 8.5))
        lx += 92
    for place in range(1, 7):
        y = top + (place - 1) * pitch + pitch / 2
        out.append(text(left - 10, y + 3, ["1st", "2nd", "3rd", "4th", "5th", "6th"][place - 1] + " place", 8.5, "end", INK))
        out.append(line(left - 4, y + pitch / 2, W - 4, y + pitch / 2, GRID))
        x = left + 4
        for kind in ("generalist", "specialist"):
            n = sum(int(s["place_of_6"]) == place and s["kind"] == kind for s in rows)
            for _ in range(n):
                out.append(mark(kind, x, y, r))
                x += step
            if n:
                x += 4
        total = sum(int(s["place_of_6"]) == place for s in rows)
        out.append(text(x + 2, y + 3, total, 8))
    save("fig_places", W, int(top + 6 * pitch + 6), out)


if __name__ == "__main__":
    commit_times()
    commit_mean()
    commit_counts()
    code_lines()
    own_rank()
    own_rank_bars()
    scatter()
    hidden_gap()
    places()
    heatmap()
