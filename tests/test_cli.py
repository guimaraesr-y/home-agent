"""CLI commands, validation, and error handling with no real LAN requests."""

import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch
from urllib.error import HTTPError

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import hardware_check
import home_agent
import ota
import quality


class CliTest(unittest.TestCase):
    def test_all_local_commands(self):
        with tempfile.TemporaryDirectory() as directory:
            image = Path(directory) / "signed.bin"
            image.write_bytes(b"firmware")
            cases = [
                (["health"], "/health"),
                (["diagnostics"], "/diagnostics"),
                (["wake"], "/wake"),
                (["mode", "manual"], "/mode?mode=manual"),
                (
                    ["config", "192.168.1.2", "02:00:00:00:00:01", "445", "--alternate-port", "80"],
                    "/config",
                ),
                (["ota", str(image)], "/ota"),
            ]
            for args, route in cases:
                with (
                    self.subTest(route=route),
                    patch.object(sys, "argv", ["home_agent.py", "192.168.1.3", *args]),
                    patch.dict(os.environ, {"HOME_AGENT_TOKEN": "test-token"}),
                    patch.object(home_agent, "request", return_value={"ok": True}) as req,
                    patch("builtins.print") as output,
                ):
                    home_agent.main()
                    self.assertEqual(req.call_args.args[:3], ("192.168.1.3", "test-token", route))
                    self.assertEqual(json.loads(output.call_args.args[0]), {"ok": True})
                    if route == "/config":
                        self.assertIn(b"alternate_port=80", req.call_args.args[3])
                    if route == "/ota":
                        self.assertIn(b"firmware", req.call_args.args[3])

    def test_prompt_token(self):
        with (
            patch.object(sys, "argv", ["home_agent.py", "127.0.0.1", "health"]),
            patch.dict(os.environ, {"HOME_AGENT_TOKEN": ""}),
            patch.object(home_agent.getpass, "getpass", return_value="prompt-token"),
            patch.object(home_agent, "request", return_value={}) as req,
            patch("builtins.print"),
        ):
            home_agent.main()
            self.assertEqual(req.call_args.args[1], "prompt-token")

    def test_invalid_addresses_and_port(self):
        for ip in ("8.8.8.8", "0.0.0.0", "224.0.0.1", "not-ip"):
            with self.subTest(ip=ip), self.assertRaises(ValueError):
                home_agent.request(ip, "test", "/health")
        for port in (0, 65536):
            with self.assertRaises(ValueError):
                home_agent.request("127.0.0.1", "test", "/health", port=port)


class SigningTest(unittest.TestCase):
    def test_invalid_pem_and_short_signature(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)
            (p / "key").write_text("not a key", encoding="ascii")
            (p / "firmware").write_bytes(b"test")
            with self.assertRaises(ValueError):
                ota.header(p / "key", p / "header")
            with (
                patch.object(
                    ota.subprocess,
                    "run",
                    return_value=subprocess.CompletedProcess([], 0, stdout=b"short"),
                ),
                self.assertRaises(ValueError),
            ):
                ota.sign(p / "key", p / "firmware", p / "signed")
            self.assertFalse((p / "signed").exists())

    def test_signing_cli_dispatch(self):
        for command, args in (("header", ["pub", "out"]), ("sign", ["key", "bin", "out"])):
            with (
                patch.object(sys, "argv", ["ota.py", command, *args]),
                patch.object(ota, command) as handler,
            ):
                ota.main()
                handler.assert_called_once_with(*args)


class SmokeTest(unittest.TestCase):
    @staticmethod
    def unauthorized():
        return HTTPError("http://127.0.0.1/health", 401, "test", {}, None)

    def test_smoke_with_and_without_wake(self):
        diag = dict(
            version="0.3.0",
            online=True,
            storage_ready=True,
            mode_persisted=True,
            mode="auto",
            state="online",
        )
        for wake in (False, True):
            replies = [self.unauthorized(), self.unauthorized(), diag]
            if wake:
                replies.append(dict(status="packet_sent", boot_confirmed=False))
            with (
                patch.object(
                    sys, "argv", ["hardware_check.py", "127.0.0.1", *(["--wake"] if wake else [])]
                ),
                patch.dict(os.environ, {"HOME_AGENT_TOKEN": "test"}),
                patch.object(hardware_check, "request", side_effect=replies) as req,
                patch("builtins.print"),
            ):
                hardware_check.main()
                self.assertEqual(req.call_count, 4 if wake else 3)

    def test_smoke_fails_when_unauthenticated_request_succeeds(self):
        with (
            patch.object(sys, "argv", ["hardware_check.py", "127.0.0.1"]),
            patch.dict(os.environ, {"HOME_AGENT_TOKEN": "test"}),
            patch.object(hardware_check, "request", return_value={}),
            self.assertRaises(RuntimeError),
        ):
            hardware_check.main()


class QualityTest(unittest.TestCase):
    def test_tracked_files_only(self):
        with patch.object(
            quality.subprocess,
            "check_output",
            return_value=b"firmware/x.ino\0firmware/y.h\0tools/x.py\0README.md\0",
        ):
            self.assertEqual(
                quality.source_files(),
                (
                    [str(Path("firmware/x.ino")), str(Path("firmware/y.h"))],
                    [str(Path("tools/x.py"))],
                ),
            )

    def test_quality_check_and_fix(self):
        for args, expected_count in (([], 4), (["--fix"], 8)):
            with (
                patch.object(sys, "argv", ["quality.py", *args]),
                patch.object(quality, "source_files", return_value=(["x.h"], ["x.py"])),
                patch.object(quality, "run", return_value=0) as run,
                patch.object(quality, "check_spacing", return_value=0),
            ):
                self.assertEqual(quality.main(), 0)
                self.assertEqual(run.call_count, expected_count)
        with (
            patch.object(sys, "argv", ["quality.py"]),
            patch.object(quality, "source_files", return_value=(["x.h"], ["x.py"])),
            patch.object(quality, "run", return_value=1),
            patch.object(quality, "check_spacing", return_value=0),
        ):
            self.assertEqual(quality.main(), 1)

    def test_run_resolves_executable(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)
            (p / "tool.exe").touch()
            with (
                patch.object(quality.sysconfig, "get_path", return_value=directory),
                patch.object(quality.subprocess, "run", return_value=Mock(returncode=2)) as run,
            ):
                self.assertEqual(quality.run("tool", "--check"), 2)
                self.assertEqual(run.call_args.args[0], [str(p / "tool.exe"), "--check"])
                with self.assertRaises(SystemExit):
                    quality.run("missing")
