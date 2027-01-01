#!/usr/bin/env python3
"""collect_times.py -- build times.csv from the Slurm output files.

    python3 analysis/collect_times.py *.out            (writes times.csv)
    python3 analysis/collect_times.py -o ../times.csv *.out

Takes every line that knn printed as
    CSV,job,step,data,part,p,thread,total,mode,compute,wait,reduce[,bs[,n]]
(TEST lines from the -n / -v check runs are ignored), and adds, from the
sacct table each job prints at its end, the cores per process and the
MaxRSS of the same job step, and from the first line ("job N on cn...")
the nodes the job ran on.  Rows already in the output file are kept;
a (job, step) seen again is replaced.  Only the standard library.
"""
import argparse, csv, re, sys

COLS = ["job", "step", "data", "part", "p", "thread", "total",
        "mode", "compute", "wait", "reduce", "bs", "n", "cpus_per_task", "maxrss_mb",
        "nodes", "nnodes"]
CSV_COLS = COLS[:13]      # what knn prints (older runs: no n, and the oldest no bs)
FULL_N = {"mnist": 70000, "sift1m": 1000000, "gist1m": 1000000, "personal": 524288}

# sacct line:  2828024.3   64   128   00:00:41   51234K   COMPLETED
SACCT = re.compile(r"^(\d+)\.(\d+)\s+(\d+)\s+(\d+)\s+\S+\s+(\S+)\s+\S+")
JOBLINE = re.compile(r"^job (\d+) on (\S+)")     # first line of every job script
UNIT = {"K": 1 / 1024, "M": 1, "G": 1024, "T": 1024 * 1024}


def count_nodes(s):
    """cn43 -> 1;  cn[32-33,43] -> 3;  cn[1-4] -> 4"""
    m = re.match(r"^[A-Za-z]+\[(.*)\]$", s or "")
    if not m:
        return 1 if s else ""
    n = 0
    for part in m.group(1).split(","):
        a, _, b = part.partition("-")
        n += int(b) - int(a) + 1 if b else 1
    return n


def rss_mb(text):
    m = re.match(r"^([\d.]+)([KMGT]?)$", text)
    if not m:
        return ""
    return "%.1f" % (float(m.group(1)) * UNIT.get(m.group(2) or "K", 1 / 1024))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("-o", "--out", default="times.csv")
    a = ap.parse_args()

    rows, extra, nodes = {}, {}, {}
    try:
        with open(a.out) as f:
            for r in csv.DictReader(f):
                rows[(r["job"], r["step"])] = r
    except FileNotFoundError:
        pass

    for name in a.files:
        with open(name, errors="replace") as f:
            for line in f:
                line = line.strip()
                if line.startswith("CSV,"):
                    v = line.split(",")[1:]
                    if len(v) < 11 or v[0] == "-":
                        continue          # not run under Slurm: no job, no record
                    r = dict(zip(CSV_COLS, v))
                    r.setdefault("bs", "512")      # runs before bs was printed
                    r.setdefault("n", str(FULL_N.get(r["data"], "")))   # before n was
                    rows[(r["job"], r["step"])] = r
                m = JOBLINE.match(line)
                if m:
                    nodes[m.group(1)] = m.group(2).rstrip(",")
                m = SACCT.match(line)
                if m:
                    job, step, ntasks, cpus, rss = m.groups()
                    extra[(job, step)] = (int(cpus) // max(int(ntasks), 1), rss_mb(rss))

    for key, r in rows.items():
        if key in extra:
            r["cpus_per_task"], r["maxrss_mb"] = extra[key]
        if key[0] in nodes:
            r["nodes"] = nodes[key[0]]
        r["nnodes"] = count_nodes(r.get("nodes", ""))

    out = sorted(rows.values(), key=lambda r: (int(r["job"]), int(r["step"])))
    with open(a.out, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=COLS, extrasaction="ignore")
        w.writeheader()
        for r in out:
            if not r.get("bs"):
                r["bs"] = "512"
            if not r.get("n"):
                r["n"] = str(FULL_N.get(r["data"], ""))
            w.writerow({c: r.get(c, "") for c in COLS})
    print("%s: %d runs" % (a.out, len(out)), file=sys.stderr)


if __name__ == "__main__":
    main()
