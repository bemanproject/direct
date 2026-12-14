# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import os
import subprocess
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("bench_variants.sh")


class BenchVariantsTest(unittest.TestCase):
    def run_script(self, *args):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            log = directory / "commands.log"
            fake = directory / "fake-command"
            fake.write_text('#!/bin/sh\nprintf "%s\\n" "$*" >> "$COMMAND_LOG"\n')
            fake.chmod(0o755)
            (directory / "cmake").symlink_to(fake)
            (directory / "python3").symlink_to(fake)
            env = os.environ.copy()
            env["COMMAND_LOG"] = str(log)
            env["PATH"] = f"{directory}:{env['PATH']}"
            result = subprocess.run(
                ["/bin/bash", SCRIPT, *args],
                cwd=directory,
                env=env,
                check=False,
                capture_output=True,
                text=True,
            )
            commands = log.read_text().splitlines() if log.exists() else []
            return result, commands, directory

    def test_uses_source_directory_and_separate_raw_directories(self):
        result, commands, caller = self.run_script(
            "appleclang-release", "--raw-dir", "raw output", "--smoke"
        )

        self.assertEqual(result.returncode, 0, result.stderr)
        source = SCRIPT.parent.parent
        configure_commands = [command for command in commands if "--preset" in command]
        self.assertEqual(len(configure_commands), 3)
        self.assertTrue(all(f"-S {source}" in command for command in configure_commands))
        for name in ("static", "static-ipo", "shared"):
            self.assertTrue(
                any(f"--raw-dir raw output/{name}" in command for command in commands),
                commands,
            )
        self.assertNotEqual(caller, source)

    def test_rejects_json_output_option_before_configuring(self):
        result, commands, _ = self.run_script("appleclang-release", "--json", "result.json")

        self.assertEqual(result.returncode, 2)
        self.assertIn("--json is managed by bench_variants.sh", result.stderr)
        self.assertEqual(commands, [])

    def test_accepts_no_multirun_options(self):
        result, commands, _ = self.run_script("appleclang-release")

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len([command for command in commands if "multirun.py" in command]), 3)


if __name__ == "__main__":
    unittest.main()
