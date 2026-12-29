#!/usr/bin/env python3
"""Compare two benchmark CSVs. Exit 1 if any median regressed past the threshold."""
import argparse
import csv
import sys


def load(path):
    with open(path, newline="") as f:
        return {(r["workload"], int(r["n"])): float(r["median_ns_op"]) for r in csv.DictReader(f)}


p = argparse.ArgumentParser(description=__doc__)
p.add_argument("baseline")
p.add_argument("current")
p.add_argument("--threshold", type=float, default=10.0, help="percent (default 10)")
a = p.parse_args()

old, new = load(a.baseline), load(a.current)
shared = [k for k in old if k in new]
if not shared:
    sys.exit("no matching rows")

regressed = False
for key in shared:
    delta = (new[key] - old[key]) / old[key] * 100 if old[key] else 0.0
    flag = "  REGRESSION" if delta > a.threshold else ""
    regressed |= bool(flag)
    print(f"{key[0]:<18}{key[1]:>9}{old[key]:>10.1f}{new[key]:>10.1f}{delta:>+9.1f}%{flag}")

sys.exit(1 if regressed else 0)
