"""Run the pinned source formatters and linters on versioned project code."""

import argparse
import subprocess
import sysconfig
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CPP_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".ino"}


def source_files():
    # Only tracked project sources, never credentials or build outputs.
    raw = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
    paths = [Path(p) for p in raw.decode("utf-8").split("\0") if p]
    cpp = [str(p) for p in paths if p.suffix in CPP_SUFFIXES]
    python = [str(p) for p in paths if p.suffix == ".py"]
    return cpp, python


def run(tool, *args):
    scripts = Path(sysconfig.get_path("scripts"))
    executable = scripts / tool
    if not executable.is_file() and (scripts / (tool + ".exe")).is_file():
        executable = scripts / (tool + ".exe")
    if not executable.is_file():
        raise SystemExit(f"Missing {tool}; install requirements-dev.txt in this Python environment")
    return subprocess.run([str(executable), *args], cwd=ROOT, check=False).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fix", action="store_true", help="Format code and apply safe lint fixes")
    args = parser.parse_args()
    cpp, python = source_files()
    results = []
    if args.fix:
        results.append(run("clang-format", "-i", *cpp))
        results.append(run("ruff", "format", *python))
        results.append(run("ruff", "check", "--fix", *python))
        results.append(run("ruff", "format", *python))
    results.append(run("clang-format", "--dry-run", "--Werror", *cpp))
    results.append(run("cpplint", "--quiet", *cpp))
    results.append(run("ruff", "check", *python))
    results.append(run("ruff", "format", "--check", *python))
    return int(any(results))


if __name__ == "__main__":
    raise SystemExit(main())
