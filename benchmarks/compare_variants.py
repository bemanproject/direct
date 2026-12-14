#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Compare aggregate benchmark results from several build regimes."""

import argparse
import json
import sys
from pathlib import Path


def parse_variant(value):
    label, separator, filename = value.partition("=")
    if not separator or not label or not filename:
        raise argparse.ArgumentTypeError("variants must have the form LABEL=FILE")
    return label, Path(filename)


def load_rows(label, filename):
    try:
        with filename.open() as stream:
            document = json.load(stream)
        rows = document["results"]
        by_key = {(row["title"], row["name"]): row for row in rows}
        if len(by_key) != len(rows):
            raise ValueError("duplicate benchmark rows")
        return by_key
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise ValueError(f"cannot read {label} results from {filename}: {error}") from error


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "variants",
        metavar="LABEL=FILE",
        nargs="+",
        type=parse_variant,
        help="an aggregate JSON file produced by multirun.py",
    )
    args = parser.parse_args()

    labels = [label for label, _ in args.variants]
    if len(labels) != len(set(labels)):
        parser.error("variant labels must be unique")
    if not labels or labels[0] != "static":
        parser.error("the first variant must be static=FILE")

    try:
        variants = [(label, load_rows(label, filename)) for label, filename in args.variants]
    except ValueError as error:
        parser.error(str(error))

    baseline = variants[0][1]
    for label, rows in variants[1:]:
        if rows.keys() != baseline.keys():
            parser.error(f"{label} does not contain the same benchmark rows as static")
        for key, row in rows.items():
            for field in ("unit", "batch", "epochs", "runs"):
                if row.get(field) != baseline[key].get(field):
                    parser.error(f"{label} uses a different {field} for {key[0]} / {key[1]}")

    headings = ["benchmark", "row", "unit", "static min"]
    for label in labels[1:]:
        headings.extend([f"{label} min", f"{label} speedup"])
    print("| " + " | ".join(headings) + " |")
    print("| " + " | ".join("---" for _ in headings) + " |")

    for key, static_row in baseline.items():
        static_min = static_row["min_ns"]
        values = [key[0], key[1], f"ns/{static_row['unit']}", f"{static_min:.2f}"]
        for _, rows in variants[1:]:
            variant_min = rows[key]["min_ns"]
            relative = f"{static_min / variant_min:.2f}x" if static_min > 0 and variant_min > 0 else "n/a"
            values.extend([f"{variant_min:.2f}", relative])
        print("| " + " | ".join(values) + " |")

    return 0


if __name__ == "__main__":
    sys.exit(main())
