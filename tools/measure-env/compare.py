#!/usr/bin/env python3
"""Compare the leak (live-at-exit) tables of two heaptrack_print outputs.

Usage: compare.py <baseline-leaks.txt> <candidate-leaks.txt>
"""

import re
import sys


def parse(path):
    text = open(path).read()
    if "\nMEMORY LEAKS\n" not in text:
        return []
    lines = text.split("\nMEMORY LEAKS\n", 1)[1].splitlines()
    entries, cur = [], None
    for line in lines:
        stripped = line.strip()
        m = re.match(r"([\d.]+[KMG]) leaked over (\d+) calls? from", stripped)
        if m:
            cur = {"size": m.group(1), "calls": int(m.group(2)), "stack": []}
            entries.append(cur)
        elif cur is not None and stripped:
            cur["stack"].append(stripped)
    return entries


def kib(value):
    number, unit = float(value[:-1]), value[-1]
    return number * {"K": 1, "M": 1024, "G": 1024 ** 2}[unit]


def stack_key(entry):
    app, libs = [], []
    for line in entry["stack"]:
        if line.startswith("in /"):
            libs.append(line.rsplit("/", 1)[-1])
        elif not line.startswith("0x"):
            app.append(line.split(" [clone")[0])
    if app:
        return " <- ".join(app[:3])
    return "lib:" + (libs[0] if libs else "?")


def aggregate(path):
    totals = {}
    for entry in parse(path):
        key = stack_key(entry)
        size, calls = totals.get(key, (0.0, 0))
        totals[key] = (size + kib(entry["size"]), calls + entry["calls"])
    return totals


def main():
    base = aggregate(sys.argv[1])
    candidate = aggregate(sys.argv[2])
    rows = []
    for key in set(base) | set(candidate):
        before = base.get(key, (0.0, 0))
        after = candidate.get(key, (0.0, 0))
        rows.append((after[0] - before[0], after[0], before[0], after[1] - before[1], key))
    rows.sort(reverse=True)
    print(f"{'delta_KiB':>10} {'after':>9} {'before':>9} {'dcalls':>8}  stack")
    for delta, after, before, dcalls, key in rows[:20]:
        print(f"{delta:10.1f} {after:9.1f} {before:9.1f} {dcalls:8d}  {key[:110]}")
    total_after = sum(v[0] for v in candidate.values())
    total_before = sum(v[0] for v in base.values())
    print(f"total live at exit: {total_before/1024:.2f} MiB -> {total_after/1024:.2f} MiB")


if __name__ == "__main__":
    main()
