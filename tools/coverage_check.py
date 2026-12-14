"""Build instrumented host tests and enforce documented coverage gates.

Run via uv run --locked python tools/coverage_check.py. Requires G++ and its
matching gcov on PATH. Reports are generated under build/coverage; no device
is accessed. The hardware sketch and SDK are deliberately not measured.
"""

import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / "build" / "coverage"
CPP = REPORT / "cpp"
CPP_SCOPE = {
    "icmp_probe.h",
    "mode_record.h",
    "ota.h",
    "settings_record.h",
    "settings_store.h",
    "wake_policy.h",
    "wol.h",
}
# Arduino-dependent translation units are compiled by firmware CI, not host-instrumented.
RUNTIME_SCOPE = {
    "agent.h",
    "agent_config.h",
    "agent.cpp",
    "agent_http.cpp",
    "agent_monitor.cpp",
    "agent_network.cpp",
    "agent_settings.cpp",
    "home_agent.ino",
    "config.example.h",
}
PYTHON_SCOPE = "tools"
CPP_LINE_MIN = 95
CPP_BRANCH_MIN = 70
PYTHON_MIN = 90


def run(*args, env=None):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True, env=env)


def cpp_coverage():
    tracked = subprocess.check_output(
        ["git", "ls-files", "firmware/home_agent"], cwd=ROOT, text=True
    ).splitlines()
    headers = {
        Path(path).name for path in tracked if Path(path).suffix in {".h", ".cpp", ".ino"}
    } - RUNTIME_SCOPE
    if headers != CPP_SCOPE:
        raise RuntimeError(f"Review coverage scope for changed headers: {headers ^ CPP_SCOPE}")
    CPP.mkdir(parents=True, exist_ok=True)
    # Remove only our own previous coverage artifacts so runs never accumulate counts.
    for pattern in ("*_test.gcda", "*_test.gcno", "*_test.o", "*_test.exe", "*_test"):
        for path in CPP.glob(pattern):
            if path.is_file():
                path.unlink()
    compiler = os.environ.get("CXX", "g++")
    gcov = os.environ.get("GCOV", "gcov")
    for test in sorted((ROOT / "tests").glob("*_test.cpp")):
        obj = CPP / (test.stem + ".o")
        executable = CPP / (test.stem + (".exe" if os.name == "nt" else ""))
        run(
            compiler,
            "-std=c++11",
            "-O0",
            "-Wall",
            "-Wextra",
            "-Werror",
            "--coverage",
            "-I",
            "tests/fakes",
            "-c",
            test,
            "-o",
            obj,
        )
        run(compiler, "--coverage", obj, "-o", executable)
        run(executable)
    run(
        sys.executable,
        "-m",
        "gcovr",
        "--root",
        ROOT,
        "--filter",
        r"firmware/home_agent/.*",
        "--gcov-executable",
        gcov,
        "--exclude-throw-branches",
        "--exclude-unreachable-branches",
        "--json",
        REPORT / "cpp.json",
        "--xml",
        REPORT / "cpp.xml",
        "--txt",
        "--print-summary",
        "--fail-under-line",
        CPP_LINE_MIN,
        "--fail-under-branch",
        CPP_BRANCH_MIN,
        CPP,
    )
    result = json.loads((REPORT / "cpp.json").read_text(encoding="utf-8"))
    actual = {Path(file["file"]).name for file in result["files"]}
    if actual != CPP_SCOPE:
        raise RuntimeError(
            f"Coverage scope mismatch: missing={CPP_SCOPE - actual}; extra={actual - CPP_SCOPE}"
        )


def python_coverage():
    env = dict(os.environ, COVERAGE_FILE=str(REPORT / ".coverage"))
    # The reporting driver itself is infrastructure, not application tooling.
    run(
        sys.executable,
        "-m",
        "coverage",
        "run",
        "--branch",
        "--source=" + PYTHON_SCOPE,
        "--omit=tools/coverage_check.py",
        "-m",
        "unittest",
        "discover",
        "-s",
        "tests",
        "-v",
        env=env,
    )
    run(sys.executable, "-m", "coverage", "xml", "-o", REPORT / "python.xml", env=env)
    run(sys.executable, "-m", "coverage", "json", "-o", REPORT / "python.json", env=env)
    run(
        sys.executable, "-m", "coverage", "report", "-m", "--fail-under=" + str(PYTHON_MIN), env=env
    )


def main():
    REPORT.mkdir(parents=True, exist_ok=True)
    cpp_coverage()
    python_coverage()
    print(f"Coverage reports: {REPORT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
