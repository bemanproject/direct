# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("compare_variants.py")


def aggregate(rows):
    return {"runs": 2, "results": rows}


def row(title, name, minimum):
    return {
        "title": title,
        "name": name,
        "unit": "op",
        "runs": 2,
        "min_ns": minimum,
        "median_ns": minimum,
        "max_ns": minimum,
        "spread_pct": 0.0,
        "relative": 1.0,
    }


class CompareVariantsTest(unittest.TestCase):
    def write_json(self, directory, name, contents):
        path = Path(directory, f"{name}.json")
        path.write_text(json.dumps(contents))
        return path

    def run_compare(self, *variants):
        return subprocess.run(
            [sys.executable, SCRIPT, *variants],
            check=False,
            capture_output=True,
            text=True,
        )

    def test_reports_each_regime_relative_to_static(self):
        with tempfile.TemporaryDirectory() as tmp:
            static = self.write_json(tmp, "static", aggregate([row("access", "direct", 10.0)]))
            ipo = self.write_json(tmp, "static-ipo", aggregate([row("access", "direct", 5.0)]))
            shared = self.write_json(tmp, "shared", aggregate([row("access", "direct", 20.0)]))

            result = self.run_compare(
                f"static={static}",
                f"static-ipo={ipo}",
                f"shared={shared}",
            )

            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(
                "| access | direct | ns/op | 10.00 | 5.00 | 2.00x | 20.00 | 0.50x |",
                result.stdout,
            )

    def test_rejects_a_variant_with_missing_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            static = self.write_json(tmp, "static", aggregate([row("access", "direct", 10.0)]))
            ipo = self.write_json(tmp, "static-ipo", aggregate([]))
            shared = self.write_json(tmp, "shared", aggregate([row("access", "direct", 20.0)]))

            result = self.run_compare(
                f"static={static}",
                f"static-ipo={ipo}",
                f"shared={shared}",
            )

            self.assertNotEqual(result.returncode, 0)
            self.assertIn("does not contain the same benchmark rows as static", result.stderr)

    def test_rejects_results_from_different_workloads(self):
        with tempfile.TemporaryDirectory() as tmp:
            static_row = {**row("fill", "direct", 10.0), "batch": 16}
            ipo_row = {**static_row, "batch": 1000}
            static = self.write_json(tmp, "static", aggregate([static_row]))
            ipo = self.write_json(tmp, "ipo", aggregate([ipo_row]))

            result = self.run_compare(f"static={static}", f"static-ipo={ipo}")

            self.assertNotEqual(result.returncode, 0)
            self.assertIn("uses a different batch for fill / direct", result.stderr)

    def test_reports_nonpositive_ratios_as_not_available(self):
        with tempfile.TemporaryDirectory() as tmp:
            static = self.write_json(tmp, "static", aggregate([row("access", "direct", 0.0)]))
            ipo = self.write_json(tmp, "static-ipo", aggregate([row("access", "direct", 0.0)]))

            result = self.run_compare(f"static={static}", f"static-ipo={ipo}")

            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("| access | direct | ns/op | 0.00 | 0.00 | n/a |", result.stdout)


if __name__ == "__main__":
    unittest.main()
