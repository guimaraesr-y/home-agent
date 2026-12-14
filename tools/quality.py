"""Run the pinned source formatters and linters on versioned project code."""

import argparse
import re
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


def spacing_lines(source):
    """Require a blank line between adjacent control-flow/declaration blocks.

    Only consider equally indented, non-top-level lines after a complete
    statement or closing brace. Preserve else/catch/do-while, preprocessor
    directives and comments. Clang-format handles token-level layout.
    """
    output = []
    in_comment = False
    continued = False
    raw_end = None
    for line in source.splitlines():
        stripped = line.strip()
        previous = output[-1] if output else ""
        old = previous.strip()
        same_indent = len(line) - len(line.lstrip()) == len(previous) - len(previous.lstrip())
        control = re.match(r"(if|for|while|switch)\s*\(", stripped)
        statement = re.match(r"(?!else\b|catch\b|while\b|case\b|default\b)[A-Za-z_]", stripped)
        # A standalone closing brace followed by a statement starts a new block.
        # Do/while is deliberately not split, nor are preprocessor continuations.
        boundary = (control and old.endswith(";")) or (
            old == "}" and (statement or (control and not stripped.startswith("while")))
        )
        if (
            boundary
            and same_indent
            and line.startswith(" ")
            and not in_comment
            and not continued
            and raw_end is None
        ):
            output.append("")
        output.append(line)
        # Never add whitespace inside raw strings, continued lines or block comments.
        # A conservative lexical guard may skip unusual literal/comment combinations.
        if raw_end is not None:
            if raw_end in line:
                raw_end = None
        else:
            raw = re.search(r'R"([^ ()\\\t\r\n]{0,16})\(', line)
            if raw:
                ending = ")" + raw.group(1) + '"'
                if ending not in line[raw.end() :]:
                    raw_end = ending
            if "/*" in line and "*/" not in line[line.index("/*") + 2 :]:
                in_comment = True
            if in_comment and "*/" in line:
                in_comment = False
        continued = stripped.endswith("\\")
    return "\n".join(output) + ("\n" if source.endswith("\n") else "")


def check_spacing(paths, fix=False):
    failed = False
    for name in paths:
        path = ROOT / name
        original = path.read_text(encoding="utf-8")
        formatted = spacing_lines(original)
        if original != formatted:
            if fix:
                path.write_text(formatted, encoding="utf-8", newline="\n")
            else:
                print(f"{name}: missing blank lines between adjacent control-flow blocks")
                failed = True
    return int(failed)


def run(tool, *args):
    scripts = Path(sysconfig.get_path("scripts"))
    executable = scripts / tool
    if not executable.is_file() and (scripts / (tool + ".exe")).is_file():
        executable = scripts / (tool + ".exe")
    if not executable.is_file():
        raise SystemExit(f"Missing {tool}; run uv sync --locked and use uv run")
    return subprocess.run([str(executable), *args], cwd=ROOT, check=False).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fix", action="store_true", help="Format code and apply safe lint fixes")
    args = parser.parse_args()
    cpp, python = source_files()
    results = []
    if args.fix:
        results.append(run("clang-format", "-i", *cpp))
        results.append(check_spacing(cpp, fix=True))
        results.append(run("ruff", "format", *python))
        results.append(run("ruff", "check", "--fix", *python))
        results.append(run("ruff", "format", *python))
    results.append(run("clang-format", "--dry-run", "--Werror", *cpp))
    results.append(run("cpplint", "--quiet", *cpp))
    results.append(check_spacing(cpp))
    results.append(run("ruff", "check", *python))
    results.append(run("ruff", "format", "--check", *python))
    return int(any(results))


if __name__ == "__main__":
    raise SystemExit(main())
