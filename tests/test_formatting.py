"""Prevent accidental removal of the C++ definition-spacing rule."""

import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class FormattingTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("clang-format"), "Install the dev dependency group")
    def test_definition_spacing_is_enforced_in_headers_and_sketches(self):
        compact = "int first() {\n  return 1;\n}\nint second() {\n  return 2;\n}\n"
        readable = compact.replace("}\nint", "}\n\nint")
        for suffix in ("h", "ino"):
            cmd = [
                "clang-format",
                "--dry-run",
                "--Werror",
                f"--assume-filename=firmware/home_agent/test.{suffix}",
            ]
            with self.subTest(suffix=suffix):
                good = subprocess.run(
                    cmd, input=readable, text=True, capture_output=True, cwd=ROOT, check=False
                )
                self.assertEqual(good.returncode, 0, good.stderr)
                bad = subprocess.run(
                    cmd, input=compact, text=True, capture_output=True, cwd=ROOT, check=False
                )
                self.assertNotEqual(bad.returncode, 0)
