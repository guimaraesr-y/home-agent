"""Prevent accidental removal of the C++ definition-spacing rule."""

import contextlib
import io
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from quality import check_spacing, spacing_lines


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


class BlockSpacingTest(unittest.TestCase):
    def test_guards_and_variable_groups(self):
        compact = (
            "void run() {\n"
            "  int n = 1;\n"
            "  if (n) {\n"
            "    return;\n"
            "  }\n"
            "  if (!n) {\n"
            "    return;\n"
            "  }\n"
            "  int x = 2;\n"
            "}\n"
        )
        expected = (
            compact.replace("n = 1;\n", "n = 1;\n\n")
            .replace("  }\n  if", "  }\n\n  if")
            .replace("  }\n  int", "  }\n\n  int")
        )
        self.assertEqual(spacing_lines(compact), expected)
        self.assertEqual(spacing_lines(expected), expected)

    def test_preserves_else_do_while_comments_macros_and_no_final_newline(self):
        source = (
            "  if (ready) {\n"
            "    work();\n"
            "  } else {\n"
            "    stop();\n"
            "  }\n"
            "  while (ready);\n"
            "  /* comment\n"
            "  code;\n"
            "  if (comment)\n"
            "  */\n"
            "#define EXAMPLE \\\n"
            "  work(); \\\n"
            "  if (ready) work();"
        )
        self.assertEqual(spacing_lines(source), source)

    def test_check_and_fix_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "test.h"
            path.write_text("  int n = 0;\n  if (n) {\n  }\n", encoding="utf-8")
            with patch("quality.ROOT", root), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(check_spacing(["test.h"]), 1)
                self.assertEqual(check_spacing(["test.h"], fix=True), 0)
                self.assertEqual(check_spacing(["test.h"]), 0)
            self.assertIn("n = 0;\n\n", path.read_text(encoding="utf-8"))

    def test_raw_string_and_inline_block_comment_are_preserved(self):
        source = (
            '  const char* text = R"sample(\n'
            "  text;\n"
            "  if (inside_literal)\n"
            '  )sample";\n'
            "  work(); /* comment\n"
            "  code;\n"
            "  if (inside_comment)\n"
            "  */\n"
        )
        self.assertEqual(spacing_lines(source), source)
