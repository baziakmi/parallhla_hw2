#!/usr/bin/env python3
"""plots.py -- every figure and table of the report, from times.csv only.

    python3 analysis/plots.py times.csv            -> plots/*.png, plots/tables.md

Needs matplotlib (pip install matplotlib).  A figure whose runs are not in
times.csv yet is skipped with a message, so this can run at any time.
When a case was run more than once, the MEDIAN is plotted, and the tables
give how many runs it is (n).
"""
import csv, os, statistics, sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# colours: validated categorical slots (light surface), and text inks
PART_COLOR = {1: "#257de0", 2: "#f47230", 3: "#00b894"}
INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
FAISS = {"mnist": 1.9, "sift1m": 171.0, "gist1m": 381.0}   # README, 128 processes
DATASETS = ["mnist", "sift1m", "personal", "gist1m"]

plt.rcParams.update({
    "font.size": 9, "axes.edgecolor": INK2, "axes.labelcolor": INK2,
    "xtick.color": INK2, "ytick.color": INK2, "axes.titlecolor": INK,
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6,
    "axes.axisbelow": True, "legend.frameon": False, "savefig.dpi": 200,
})


def load(path):
    rows = []
    with open(path) as f:
        for r in csv.DictReader(f):
            for k in ("part", "p", "thread"):
                r[k] = int(r[k])
            for k in ("total", "compute", "wait", "reduce"):
                r[k] = float(r[k]) if r.get(k) not in (None, "") else None
            r["maxrss_mb"] = float(r["maxrss_mb"]) if r.get("maxrss_mb") else None
            r["bs"] = int(r.get("bs") or 512)
            FULL = {"mnist": 70000, "sift1m": 1000000, "gist1m": 1000000, "personal": 524288}
            r["n"] = int(r.get("n") or FULL.get(r["data"], 0))
            r["full"] = r["n"] == FULL.get(r["data"], r["n"])
            nn = r.get("nnodes")
            r["nnodes"] = int(nn) if nn not in (None, "") else 1
            c = r.get("cpus_per_task")
            r["cpus"] = int(c) if c else (1 if r["p"] == 128 else 2)
            rows.append(r)
    return rows


def pick(rows, **kw):
    return [r for r in rows if all(r.get(k) == v for k, v in kw.items())]


def med(rows, key="total"):
    v = [r[key] for r in rows if r[key] is not None]
    return (statistics.median(v), len(v)) if v else (None, 0)


def fmt(x, nd=2):
    return "–" if x is None else ("%.*f" % (nd, x))


def nice_log_y(ax):
    """plain-number ticks (1, 2, 5 x 10^k) on a log y axis"""
    lo, hi = ax.get_ylim()
    t, k = [], 10 ** int(__import__("math").floor(__import__("math").log10(lo)))
    while k <= hi * 10:
        for m in (1, 2, 5):
            if lo <= m * k <= hi:
                t.append(m * k)
        k *= 10
    ax.set_yticks(t, ["%g" % v for v in t])
    ax.minorticks_off()


def save(fig, name, outdir):
    fig.tight_layout()
    fig.savefig(os.path.join(outdir, name), facecolor="white")
    plt.close(fig)
    print("wrote", os.path.join(outdir, name))


# ---------------------------------------------------------------- figures

def same_job(rows, **kw):
    """The runs of ONE job for this case: the latest job that ran all three
    parts (so their ratios compare like with like), else every run."""
    rs = pick(rows, **kw)
    full = [j for j in {r["job"] for r in rs}
            if {r["part"] for r in rs if r["job"] == j} >= {1, 2, 3}]
    if full:
        j = max(full, key=int)
        return [r for r in rs if r["job"] == j]
    return rs


def fig_datasets(allrows, outdir, md):
    """For each data set, the tile size BS that gave the shorter Part 1 (or,
    with no Part 1, any part) at 64 x 2: the table before/after shows both."""
    base = dict(mode="both", p=64, thread=1, cpus=2)
    present = [d for d in DATASETS if pick(allrows, data=d, **base)]
    src, bsof = {}, {}
    for d in present:
        best = None
        for b in sorted({r["bs"] for r in pick(allrows, data=d, **base)}):
            rs = same_job(allrows, data=d, bs=b, **base)
            t = med(pick(rs, part=1))[0] or med(rs)[0]
            if best is None or t < best[0]:
                best = (t, b, rs)
        src[d], bsof[d] = best[2], best[1]
    rows = None
    md.append("## Time per data set and part (64 processes x 2 cores, thread on)\n")
    md.append("Each data set with the tile size BS that was faster for it (both are in the next table); "
              "the three parts of a row come from the same job.\n")
    md.append("| data | job | Part 1 (s) | Part 2 (s) | Part 3 (s) | P1/P2 | P1/P3 | FAISS, 128 proc. (s) |")
    md.append("|---|---|---|---|---|---|---|---|")
    for d in present:
        t = {pt: med(pick(src[d], data=d, part=pt, **base))[0] for pt in (1, 2, 3)}
        r2 = t[1] / t[2] if t[1] and t[2] else None
        r3 = t[1] / t[3] if t[1] and t[3] else None
        mark = " (BS %d)" % bsof[d]
        jobs = ", ".join(sorted({r["job"] for r in src[d]}))
        md.append("| %s%s | %s | %s | %s | %s | %s | %s | %s |" % (
            d, mark, jobs, fmt(t[1]), fmt(t[2]), fmt(t[3]), fmt(r2), fmt(r3), fmt(FAISS.get(d), 1)))
    md.append("")
    if not present:
        print("skip fig_datasets: no 64 x 2 runs yet"); return
    fig, axes = plt.subplots(1, len(present), figsize=(2.3 * len(present) + 0.6, 2.8))
    axes = [axes] if len(present) == 1 else axes
    for ax, d in zip(axes, present):
        for pt in (1, 2, 3):
            t, n = med(pick(src[d], data=d, part=pt, **base))
            if t is None:
                continue
            ax.bar(pt, t, width=0.7, color=PART_COLOR[pt], edgecolor="white", linewidth=2)
            ax.annotate("%.3g" % t, (pt, t), xytext=(0, 2), textcoords="offset points",
                        ha="center", va="bottom", color=INK, fontsize=8)
        ticks, names = [1, 2, 3], ["Part 1", "Part 2", "Part 3"]
        if d in FAISS:                    # the time to beat, as a grey bar
            ax.bar(4, FAISS[d], width=0.7, color="#b3b3b3", edgecolor="white", linewidth=2)
            ax.annotate("%.3g" % FAISS[d], (4, FAISS[d]), xytext=(0, 2),
                        textcoords="offset points", ha="center", va="bottom",
                        color=INK, fontsize=8)
            ticks.append(4); names.append("FAISS*")
        ax.set_title("%s (BS %d)" % (d, bsof[d]))
        ax.set_xticks(ticks, names)
        ax.set_xlim(0.4, len(ticks) + 0.6)
        ax.grid(axis="x", visible=False)
        ax.set_ylim(0, ax.get_ylim()[1] * 1.12)
    axes[0].set_ylabel("time (s)")
    fig.suptitle("Time per data set, 64 processes x 2 cores, progress thread on",
                 color=INK, fontsize=10)
    fig.text(0.01, 0.01, "* FAISS: the README's time to beat, 128 processes, single precision,"
             " no hidden communication", color=INK2, fontsize=7)
    save(fig, "fig_datasets.png", outdir)


def fig_scaling(rows, outdir, md):
    base = dict(data="personal", mode="both", thread=1, cpus=2)
    ps = sorted({r["p"] for r in pick(rows, **base)})
    md.append("## Personal data set as p grows (2 cores per process, thread on)\n")
    md.append("| p | Part 1 (s) | Part 2 (s) | Part 3 (s) | speedup P1 vs p=%s | efficiency P1 |"
              % (ps[0] if ps else "?"))
    md.append("|---|---|---|---|---|---|")
    t1_first = med(pick(rows, part=1, p=ps[0], **base))[0] if ps else None
    for p in ps:
        t = {pt: med(pick(rows, part=pt, p=p, **base))[0] for pt in (1, 2, 3)}
        sp = t1_first / t[1] if t1_first and t[1] else None
        ef = sp / (p / ps[0]) if sp else None
        md.append("| %d | %s | %s | %s | %s | %s |" % (p, fmt(t[1]), fmt(t[2]), fmt(t[3]),
                                                       fmt(sp), fmt(ef)))
    md.append("")
    if len(ps) < 2:
        print("skip fig_scaling: fewer than 2 values of p"); return
    fig, ax = plt.subplots(figsize=(4.6, 3.2))
    for pt in (1, 2, 3):
        xs, ys = [], []
        for p in ps:
            t = med(pick(rows, part=pt, p=p, **base))[0]
            if t is not None:
                xs.append(p); ys.append(t)
        if xs:
            ax.plot(xs, ys, color=PART_COLOR[pt], linewidth=2, marker="o", markersize=6,
                    markeredgecolor="white", markeredgewidth=1.5, label="Part %d" % pt)
    if t1_first:
        ax.plot(ps, [t1_first * ps[0] / p for p in ps], color=INK2, linestyle="--",
                linewidth=1, label="ideal (Part 1, 1/p)")
    ax.set_xscale("log", base=2); ax.set_yscale("log")
    ax.set_xticks(ps, [str(p) for p in ps]); ax.minorticks_off()
    ax.set_xlim(ps[0] / 1.3, ps[-1] * 1.6)
    nice_log_y(ax)
    ax.set_xlabel("processes p (2 cores each)"); ax.set_ylabel("time (s)")
    ax.set_title("Personal data set: time as p grows")
    ax.legend(loc="lower left", fontsize=8)
    save(fig, "fig_scaling.png", outdir)


def fig_hiding(rows, outdir, md):
    configs = [("64 x 2, thread on", dict(p=64, cpus=2, thread=1)),
               ("64 x 2, thread off", dict(p=64, cpus=2, thread=0)),
               ("128 x 1, no thread", dict(p=128, cpus=1, thread=0))]
    md.append("## Part 1: how much communication is hidden\n")
    md.append("T_comp: computation only (no messages); T_comm: communication only "
              "(no computation); T_both: the real run.  hidden = (T_comp + T_comm - T_both) / T_comm.\n"
              "The wait column is the time in MPI_Wait of the real run (max over processes): it also "
              "holds waiting for a slower neighbour, so it is not the transfer time alone.  When T_comm "
              "is ~1% of T_both, run-to-run noise is as large as T_comm and the percentage means little.\n")
    md.append("| data | configuration | T_comp (s) | T_comm (s) | T_both (s) | T_comm / T_both | wait in T_both (s) | hidden |")
    md.append("|---|---|---|---|---|---|---|---|")
    plotted = None
    for d in DATASETS:
        data = []
        for name, c in configs:
            b = dict(data=d, part=1, **c)
            tc = med(pick(rows, mode="comp", **b))[0]
            if tc is None and c["thread"] == 0 and c["cpus"] == 2:
                # computation only sends nothing, so the thread does not matter:
                # use the thread-on run on the same cores
                tc = med(pick(rows, mode="comp", **dict(b, thread=1)))[0]
            tm = med(pick(rows, mode="comm", **b))[0]
            tb = med(pick(rows, mode="both", **b))[0]
            wb = med(pick(rows, mode="both", **b), "wait")[0]
            if tm is None and tc is None:
                continue
            h = (tc + tm - tb) / tm if None not in (tc, tm, tb) and tm > 0 else None
            md.append("| %s | %s | %s | %s | %s | %s | %s | %s |" % (
                d, name, fmt(tc), fmt(tm), fmt(tb),
                "–" if None in (tm, tb) else "%.1f%%" % (100 * tm / tb), fmt(wb),
                "–" if h is None else "%.0f%%" % (100 * h)))
            data.append((name, tc, tm, tb, h))
        if data and plotted is None:
            plotted = (d, data)
    md.append("")
    if plotted is None:
        print("skip fig_hiding: no Part 1 comp/comm runs"); return
    d, data = plotted
    fig, ax = plt.subplots(figsize=(5.6, 3.2))
    labels = ["computation only", "communication only", "both (real run)"]
    w = 0.26
    for i, (name, tc, tm, tb, h) in enumerate(data):
        for j, v in enumerate((tc, tm, tb)):
            if v is None:
                continue
            x = i + (j - 1) * w
            ax.bar(x, v, width=w - 0.02, color=PART_COLOR[j + 1], edgecolor="white",
                   linewidth=2, label=labels[j] if i == 0 else None)
            ax.annotate("%.3g" % v, (x, v), xytext=(0, 2), textcoords="offset points",
                        ha="center", va="bottom", fontsize=7, color=INK)
    ax.set_xticks(range(len(data)), [x[0] for x in data])
    ax.grid(axis="x", visible=False)
    ax.set_ylim(0, ax.get_ylim()[1] * 1.15)
    ax.set_ylabel("time (s)")
    ax.set_title("Part 1, %s, 128 cores three ways" % d)
    ax.legend(fontsize=8, loc="upper right")
    save(fig, "fig_hiding.png", outdir)


def fig_tiles(rows, outdir, md):
    """Tile sizes are compared only WITHIN one job: same nodes, same neighbours."""
    rs = pick(rows, data="personal", part=1, p=64, mode="both", thread=1, cpus=2)
    jobs = defaultdict(list)
    for r in rs:
        jobs[r["job"]].append(r)
    jobs = {j: v for j, v in jobs.items() if len({r["bs"] for r in v}) >= 2}
    if not jobs:
        print("skip fig_tiles: no job with two tile sizes"); return
    md.append("## Tile size BS, Part 1, personal, 64 x 2, thread on\n")
    md.append("The tile of distances G is m_c x BS doubles per process (m_c = 8192 here). "
              "Only runs of the same job (same nodes) are compared.\n")
    md.append("| job | nodes | BS | G tile (MB) | total (s) | compute (s) | vs BS = 512 |")
    md.append("|---|---|---|---|---|---|---|")
    fig, ax = plt.subplots(figsize=(4.4, 2.9))
    for ji, (j, v) in enumerate(sorted(jobs.items())):
        v = sorted(v, key=lambda r: r["bs"])
        ref = next((r["total"] for r in v if r["bs"] == 512), None)
        for r in v:
            md.append("| %s | %s | %d | %.1f | %s | %s | %s |" % (
                j, r.get("nodes") or "?", r["bs"], 8192 * r["bs"] * 8 / 1e6,
                fmt(r["total"]), fmt(r["compute"]),
                "–" if ref is None else "%.2fx" % (ref / r["total"])))
        xs = [r["bs"] for r in v]; ys = [r["total"] for r in v]
        ax.plot(xs, ys, color=PART_COLOR[1 + ji % 3], linewidth=2, marker="o", markersize=6,
                markeredgecolor="white", markeredgewidth=1.5,
                label="job %s (%s)" % (j, v[0].get("nodes") or "?"))
        for x, y in zip(xs, ys):
            ax.annotate("%.1f" % y, (x, y), xytext=(0, 6), textcoords="offset points",
                        ha="center", fontsize=7, color=INK)
    md.append("")
    allx = sorted({r["bs"] for v in jobs.values() for r in v})
    ax.set_xscale("log", base=2); ax.set_xticks(allx, [str(x) for x in allx]); ax.minorticks_off()
    ax.set_ylim(0, ax.get_ylim()[1] * 1.2)
    ax.set_xlabel("tile size BS (queries per dgemm)"); ax.set_ylabel("time (s)")
    ax.set_title("Part 1, personal, 64 x 2: tile size")
    ax.legend(fontsize=7, loc="lower right")
    save(fig, "fig_tiles.png", outdir)


def fig_n(rows, outdir, md):
    """Personal data set with n = 2^16 ... 2^20 points: one job, same p and tile."""
    rs = [r for r in rows if r["data"] == "personal" and r["mode"] == "both"]
    jobs = defaultdict(set)
    for r in rs:
        jobs[r["job"]].add(r["n"])
    if not jobs or max(len(v) for v in jobs.values()) < 3:
        print("skip fig_n: no job with 3+ values of n"); return
    j = max(jobs, key=lambda x: (len(jobs[x]), int(x)))
    rs = [r for r in rs if r["job"] == j]
    p0, bs0 = rs[0]["p"], rs[0]["bs"]
    ns = sorted({r["n"] for r in rs})
    md.append("## Personal data set as n grows (job %s, p = %d, BS = %d)\n" % (j, p0, bs0))
    md.append("Computation grows like n^2; the Part 2 reduction (and its k-best of all n points) "
              "like n; the Part 3 return like n/p.\n")
    md.append("| n | Part 1 (s) | Part 2 (s) | Part 3 (s) | P2 reduce (s) | P3 return (s) | "
              "reduce / P2 | return / P3 | P3 / P2 |")
    md.append("|---|---|---|---|---|---|---|---|---|")
    for n in ns:
        t = {pt: med(pick(rs, n=n, part=pt))[0] for pt in (1, 2, 3)}
        rd = med(pick(rs, n=n, part=2), "reduce")[0]
        rt = med(pick(rs, n=n, part=3), "reduce")[0]
        md.append("| %d | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            n, fmt(t[1]), fmt(t[2]), fmt(t[3]), fmt(rd), fmt(rt),
            "–" if not (rd is not None and t[2]) else "%.1f%%" % (100 * rd / t[2]),
            "–" if not (rt is not None and t[3]) else "%.1f%%" % (100 * rt / t[3]),
            "–" if not (t[2] and t[3]) else "%.3f" % (t[3] / t[2])))
    md.append("")
    fig, ax = plt.subplots(figsize=(4.6, 3.2))
    for pt in (1, 2, 3):
        xs = [n for n in ns if med(pick(rs, n=n, part=pt))[0]]
        ys = [med(pick(rs, n=n, part=pt))[0] for n in xs]
        if xs:
            ax.plot(xs, ys, color=PART_COLOR[pt], linewidth=2, marker="o", markersize=6,
                    markeredgecolor="white", markeredgewidth=1.5, label="Part %d" % pt)
    t1 = med(pick(rs, n=ns[-1], part=1))[0]
    if t1:
        ax.plot(ns, [t1 * (n / ns[-1]) ** 2 for n in ns], color=INK2, linestyle="--",
                linewidth=1, label="n\u00b2 (from Part 1)")
    ax.set_xscale("log", base=2); ax.set_yscale("log")
    ax.set_xticks(ns, ["2^%d" % (n.bit_length() - 1) if n & (n - 1) == 0 else str(n) for n in ns])
    ax.minorticks_off(); nice_log_y(ax)
    ax.set_xlabel("points n"); ax.set_ylabel("time (s)")
    ax.set_title("Personal data set: time as n grows (p = %d)" % p0)
    ax.legend(loc="upper left", fontsize=8)
    save(fig, "fig_n.png", outdir)


def table_network(rows, md):
    """The same run on one node and over the network (2+ nodes, Ethernet)."""
    multi = [r for r in rows if r["nnodes"] > 1]
    if not multi:
        return
    md.append("## One node against the network (2+ nodes, MPI over 10 Gb/s Ethernet)\n")
    md.append("Same data, part, p, cores per process, thread and tile; medians over runs.  "
              "wait = time in MPI_Wait (max over processes).\n")
    md.append("| data | part | p x cores | thread | BS | mode | 1 node (s) | wait | nodes | network (s) | wait | network / 1 node |")
    md.append("|---|---|---|---|---|---|---|---|---|---|---|---|")
    keys = sorted({(r["data"], r["part"], r["p"], r["cpus"], r["thread"], r["bs"], r["mode"], r["nnodes"])
                   for r in multi},
                  key=lambda k: (DATASETS.index(k[0]) if k[0] in DATASETS else 9,) + k[1:])
    for d, pt, p, c, th, b, mode, nn in keys:
        sel = dict(data=d, part=pt, p=p, cpus=c, thread=th, bs=b, mode=mode)
        one = [r for r in pick(rows, **sel) if r["nnodes"] == 1]
        net = [r for r in pick(rows, **sel) if r["nnodes"] == nn]
        t1, w1 = med(one)[0], med(one, "wait")[0]
        tn, wn = med(net)[0], med(net, "wait")[0]
        md.append("| %s | %d | %d x %d | %s | %d | %s | %s | %s | %d | %s | %s | %s |" % (
            d, pt, p, c, "on" if th else "off", b, mode, fmt(t1), fmt(w1), nn, fmt(tn), fmt(wn),
            "–" if not (t1 and tn) else "%.2fx" % (tn / t1)))
    md.append("")


def table_before_after(allrows, std, md):
    if std == 512:
        return
    base = dict(mode="both", thread=1, cpus=2)
    md.append("## Before and after the cache-sized tile (BS %d) - 2 cores per process, thread on\n" % std)
    md.append("| data | p | part | first tile, BS 512 (s) | BS %d (s) | faster by |" % std)
    md.append("|---|---|---|---|---|---|")
    keys = sorted({(r["data"], r["p"], r["part"]) for r in allrows
                   if r["bs"] == std and all(r.get(k) == v for k, v in base.items())},
                  key=lambda k: (DATASETS.index(k[0]) if k[0] in DATASETS else 9, k[1], k[2]))
    for d, p, pt in keys:
        a = med(pick(same_job(allrows, data=d, p=p, bs=512, **base), part=pt))[0]
        b = med(pick(same_job(allrows, data=d, p=p, bs=std, **base), part=pt))[0]
        md.append("| %s | %d | %d | %s | %s | %s |" % (
            d, p, pt, fmt(a), fmt(b), "–" if not (a and b) else "%.2fx" % (a / b)))
    md.append("")


def fig_variability(rows, outdir, md):
    rs = pick(rows, data="personal", part=3, p=64, mode="both", thread=1, cpus=2)
    v = [r["total"] for r in rs]
    md.append("## Part 3, personal, 64 x 2: the same run repeated\n")
    if len(v) < 2:
        md.append("(fewer than 2 runs yet)\n"); print("skip fig_variability"); return
    m, s = statistics.mean(v), statistics.stdev(v)
    md.append("| runs | mean (s) | std (s) | min (s) | max (s) | (max-min)/min |")
    md.append("|---|---|---|---|---|---|")
    md.append("| %d | %.2f | %.2f | %.2f | %.2f | %.0f%% |\n" % (
        len(v), m, s, min(v), max(v), 100 * (max(v) - min(v)) / min(v)))
    fig, ax = plt.subplots(figsize=(4.2, 2.6))
    xs = list(range(1, len(v) + 1))
    ax.plot(xs, v, linestyle="none", marker="o", markersize=8, color=PART_COLOR[3],
            markeredgecolor="white", markeredgewidth=1.5)
    ax.axhline(statistics.median(v), color=INK2, linestyle="--", linewidth=1)
    ax.annotate("median %.2f s" % statistics.median(v), (xs[-1] + 0.5, statistics.median(v)),
                xytext=(0, 3), textcoords="offset points", ha="center", va="bottom",
                fontsize=7, color=INK2)
    for x, y, r in zip(xs, v, rs):
        ax.annotate("job %s.%s" % (r["job"], r["step"]), (x, y), xytext=(0, 7),
                    textcoords="offset points", ha="center", fontsize=6, color=INK2)
    ax.set_xticks(xs, ["run %d" % x for x in xs]); ax.set_xlim(0.5, len(v) + 1.5)
    ax.grid(axis="x", visible=False)
    lo, hi = min(v), max(v); pad = max(0.1 * (hi - lo), 0.05 * hi)
    ax.set_ylim(lo - pad, hi + 2 * pad)
    ax.set_ylabel("time (s)  [axis does not start at 0]")
    ax.set_title("Part 3, personal, 64 x 2: %d identical runs" % len(v))
    save(fig, "fig_variability.png", outdir)


def fig_memory(rows, outdir, md):
    # MaxRSS below 10 MB means Slurm did not sample the step (too short):
    # leave those out.  Memory hardly depends on BS (the tile G is 1-33 MB).
    rows = [dict(r, maxrss_mb=r["maxrss_mb"] if (r["maxrss_mb"] or 0) >= 10 else None)
            for r in rows]
    # ONE tile size only: the tile G is 33.6 MB at BS 512 and 1 MB at BS 16, so
    # a median over both would mix two different memory footprints (with two
    # runs, the "median" is their mean).  BS 512: all its steps were long
    # enough for Slurm to sample them.
    if any(r["bs"] == 512 for r in rows):
        rows = [r for r in rows if r["bs"] == 512]
    mem_bs = rows[0]["bs"] if rows else 512
    md.append("## Memory per process (MaxRSS from sacct, MB), tile BS = %d\n" % mem_bs)
    md.append("| data | p | Part 1 | Part 2 | Part 3 |")
    md.append("|---|---|---|---|---|")
    keys = sorted({(r["data"], r["p"]) for r in rows
                   if r["mode"] == "both" and r["maxrss_mb"] is not None},
                  key=lambda k: (DATASETS.index(k[0]) if k[0] in DATASETS else 9, k[1]))
    for d, p in keys:
        t = {pt: med(pick(rows, data=d, p=p, part=pt, mode="both"), "maxrss_mb")[0]
             for pt in (1, 2, 3)}
        md.append("| %s | %d | %s | %s | %s |" % (d, p, fmt(t[1], 0), fmt(t[2], 0), fmt(t[3], 0)))
    md.append("\nNote: sacct samples memory every few seconds; very short steps can show too little.\n")
    base = dict(data="personal", mode="both", thread=1, cpus=2)
    ps = sorted({r["p"] for r in pick(rows, **base) if r["maxrss_mb"] is not None})
    if len(ps) < 2:
        print("skip fig_memory: MaxRSS for fewer than 2 values of p"); return
    fig, ax = plt.subplots(figsize=(4.6, 3.2))
    for pt in (1, 2, 3):
        xs, ys = [], []
        for p in ps:
            m = med(pick(rows, part=pt, p=p, **base), "maxrss_mb")[0]
            if m is not None:
                xs.append(p); ys.append(m)
        if xs:
            ax.plot(xs, ys, color=PART_COLOR[pt], linewidth=2, marker="o", markersize=6,
                    markeredgecolor="white", markeredgewidth=1.5, label="Part %d" % pt)
    ax.set_xscale("log", base=2); ax.set_yscale("log")
    ax.set_xticks(ps, [str(p) for p in ps]); ax.minorticks_off()
    ax.set_xlim(ps[0] / 1.3, ps[-1] * 1.6)
    nice_log_y(ax)
    ax.set_xlabel("processes p"); ax.set_ylabel("MaxRSS per process (MB)")
    ax.set_title("Personal data set: memory per process (BS %d)" % mem_bs)
    ax.legend(loc="lower left", fontsize=8)
    save(fig, "fig_memory.png", outdir)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "times.csv"
    outdir = sys.argv[2] if len(sys.argv) > 2 else "plots"
    os.makedirs(outdir, exist_ok=True)
    allrows = load(path)
    excl = {}
    ex_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "exclude.csv")
    if os.path.exists(ex_path):
        with open(ex_path) as f:
            excl = {r["job"]: r["reason"] for r in csv.DictReader(f)}
    dropped = [r for r in allrows if r["job"] in excl]
    allrows = [r for r in allrows if r["job"] not in excl]
    # runs over the network (2+ nodes) get their own table; every other
    # figure and table uses the one-node runs only, so medians never mix them
    # a job that varies n (jobs/n_scale.sh) is used only for "as n grows": its
    # full-size runs are on another node and would change the other medians
    njobs = {r["job"] for r in allrows if not r["full"]}
    nrows = [r for r in allrows if r["job"] in njobs and r["nnodes"] <= 1]
    allrows = [r for r in allrows if r["job"] not in njobs]
    netrows = allrows
    allrows = [r for r in allrows if r["nnodes"] <= 1]   # ...and one node
    # the standard runs: the tuned tile (BS 16) once there are such runs,
    # else the first one (BS 512).  A third argument chooses another.
    bss = {r["bs"] for r in allrows}
    std = int(sys.argv[3]) if len(sys.argv) > 3 else (16 if 16 in bss else 512)
    rows = [r for r in allrows if r["bs"] == std]
    print("%s: %d runs, %d with the standard tile BS = %d" % (path, len(allrows), len(rows), std))
    md = ["# Tables (from %s, %d runs; medians when a case ran more than once)\n"
          % (os.path.basename(path), len(allrows)),
          "Standard runs: tile BS = %d queries, used for the personal-data figures "
          "(scaling, hiding, variability).\n" % std]
    if dropped:
        md.append("## Runs left out (analysis/exclude.csv)\n")
        for j in sorted({r["job"] for r in dropped}):
            md.append("- job %s (%d runs): %s" % (j, sum(r["job"] == j for r in dropped), excl[j]))
        md.append("")
    fig_datasets(allrows, outdir, md)
    table_before_after(allrows, std, md)
    for f in (fig_scaling, fig_hiding, fig_variability):
        f(rows, outdir, md)
    fig_memory(allrows, outdir, md)
    table_network(netrows, md)
    fig_n(nrows, outdir, md)
    fig_tiles(allrows, outdir, md)
    with open(os.path.join(outdir, "tables.md"), "w") as f:
        f.write("\n".join(md) + "\n")
    print("wrote", os.path.join(outdir, "tables.md"))


if __name__ == "__main__":
    main()
