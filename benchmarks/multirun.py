#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Run a benchmark binary in fresh processes and summarize their medians."""

import argparse
import json
import math
import os
import statistics
import subprocess
import sys
import tempfile


def run_once(binary, extra_args, json_path):
    subprocess.run(
        [binary, *extra_args, "--json", json_path],
        check=True,
        stdout=subprocess.DEVNULL,
    )
    with open(json_path) as f:
        return json.load(f)["results"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", help="the beman.direct.benchmarks executable")
    parser.add_argument("--runs", type=int, default=11, help="processes to run (default: %(default)s)")
    parser.add_argument("--epochs", type=int, help="passed through to the binary")
    parser.add_argument("--smoke", action="store_true", help="passed through to the binary")
    parser.add_argument("--filter", help="passed through: run only groups whose title contains this")
    parser.add_argument("--raw-dir", help="keep each run's JSON here instead of discarding it")
    parser.add_argument("--json", help="write the aggregated results here")
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("--runs must be at least 1")

    extra = []
    if args.epochs is not None:
        extra += ["--epochs", str(args.epochs)]
    if args.smoke:
        extra.append("--smoke")
    if args.filter is not None:
        extra += ["--filter", args.filter]

    samples = {}
    settings = {}
    with tempfile.TemporaryDirectory() as tmp:
        raw_dir = args.raw_dir or tmp
        os.makedirs(raw_dir, exist_ok=True)
        for i in range(args.runs):
            print(f"run {i + 1}/{args.runs}", file=sys.stderr, flush=True)
            rows = {}
            run_settings = {}
            try:
                for result in run_once(args.binary, extra, os.path.join(raw_dir, f"run{i}.json")):
                    key = (result["title"], result["name"])
                    batch = result["batch"]
                    seconds = result["median_s"]
                    if key in rows or batch <= 0 or not math.isfinite(seconds) or seconds < 0:
                        raise ValueError(f"invalid or duplicate result {key}")
                    rows[key] = seconds
                    run_settings[key] = (result["unit"], batch, result["epochs"])
            except (OSError, subprocess.CalledProcessError, KeyError, TypeError, ValueError) as error:
                parser.exit(1, f"multirun.py: run {i + 1} failed: {error}\n")

            if not rows:
                parser.exit(1, f"multirun.py: run {i + 1} produced no results\n")
            if i == 0:
                settings = run_settings
            elif run_settings != settings:
                parser.exit(1, f"multirun.py: workload changed in run {i + 1}\n")

            for key, seconds in rows.items():
                samples.setdefault(key, []).append(seconds)

    rows = []
    for (title, name), secs in samples.items():
        unit, batch, epochs = settings[title, name]
        ns = [s * 1e9 / batch for s in secs]
        lo = min(ns)
        rows.append(
            {
                "title": title,
                "name": name,
                "unit": unit,
                "batch": batch,
                "epochs": epochs,
                "runs": len(ns),
                "min_ns": lo,
                "median_ns": statistics.median(ns),
                "max_ns": max(ns),
                "spread_pct": 100 * (max(ns) - lo) / lo if lo else 0.0,
            }
        )

    titles = list(dict.fromkeys(r["title"] for r in rows))
    for title in titles:
        group = [r for r in rows if r["title"] == title]
        base = group[0]["min_ns"]
        unit = f"ns/{group[0]['unit']}"
        print(f"\n| relative | {'min ' + unit:>14} |    median |       max | spread | {title}")
        print("|---------:|---------------:|----------:|----------:|-------:|:---")
        for r in group:
            r["relative"] = base / r["min_ns"] if r["min_ns"] else 0.0
            print(
                f"| {100 * r['relative']:7.1f}% | {r['min_ns']:14.2f} | {r['median_ns']:9.2f} |"
                f" {r['max_ns']:9.2f} | {r['spread_pct']:5.1f}% | `{r['name']}`"
            )
    print(
        f"\n{args.runs} runs. Each run reports its own median per row; min, median and max"
        " are across runs, and relative compares minimums."
    )

    if args.json:
        with open(args.json, "w") as f:
            json.dump({"runs": args.runs, "results": rows}, f, indent=2)
            f.write("\n")


if __name__ == "__main__":
    main()
