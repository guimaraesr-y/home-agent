"""Simulate full acceptance flow and failure recovery without hardware."""

import os
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest.mock import Mock, patch
from urllib.error import HTTPError

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import hardware_integration as hw


def http_error(code):
    return HTTPError("http://127.0.0.1/test", code, "test", {}, None)


class BenchScenarioTest(unittest.TestCase):
    def setUp(self):
        self.bench = hw.Bench("127.0.0.1", "test")
        self.status = dict(
            version="0.3.0",
            online=True,
            storage_ready=True,
            mode_persisted=True,
            ota_enabled=True,
            mode="manual",
            target_ip="192.168.1.2",
            target_mac="02:00:00:00:00:02",
            port=445,
            alternate_port=0,
            uptime_ms=30000,
        )

    def test_ready_retry_and_timeout(self):
        with (
            patch.object(
                self.bench,
                "call",
                side_effect=[OSError("network"), {"version": "old"}, self.status],
            ),
            patch.object(hw.time, "sleep"),
        ):
            self.assertEqual(self.bench.ready(), self.status)
        with patch.object(hw.time, "monotonic", side_effect=[0, 100]):
            with self.assertRaises(RuntimeError):
                self.bench.ready(10)

    def test_rate_limit_exhaustion_and_other_http_error(self):
        with (
            patch.object(self.bench, "call", side_effect=http_error(429)),
            patch.object(hw.time, "sleep"),
        ):
            with self.assertRaises(RuntimeError):
                self.bench.mode("auto")
            with self.assertRaises(RuntimeError):
                self.bench.config(self.status, 0)
        with patch.object(self.bench, "call", side_effect=http_error(503)):
            with self.assertRaises(HTTPError):
                self.bench.mode("auto")
            with self.assertRaises(HTTPError):
                self.bench.config(self.status, 0)

    def test_upload_dispatch(self):
        with patch.object(self.bench, "call", return_value={"ok": True}) as call:
            self.assertEqual(self.bench.upload(b"image"), {"ok": True})
            self.assertEqual(call.call_args.kwargs["timeout"], 120)
        with patch.object(self.bench, "reject") as reject:
            self.bench.upload(b"image", token="bad", status=401)
            self.assertEqual(reject.call_args.args[:2], ("/ota", 401))

    def test_reset_serial_closes_and_checks_uptime(self):
        serial = Mock()
        with (
            patch.dict(
                sys.modules, {"serial": types.SimpleNamespace(Serial=Mock(return_value=serial))}
            ),
            patch.object(self.bench, "call", return_value=self.status),
            patch.object(self.bench, "ready", return_value=dict(self.status, uptime_ms=100)),
            patch.object(hw.time, "sleep"),
        ):
            self.assertEqual(self.bench.reset_serial("FAKE")["uptime_ms"], 100)
            serial.open.assert_called_once()
            serial.close.assert_called_once()
        with (
            patch.dict(
                sys.modules, {"serial": types.SimpleNamespace(Serial=Mock(return_value=serial))}
            ),
            patch.object(self.bench, "call", return_value=self.status),
            patch.object(self.bench, "ready", return_value=self.status),
            patch.object(hw.time, "sleep"),
            self.assertRaises(AssertionError),
        ):
            self.bench.reset_serial("FAKE")

    def test_full_simulated_acceptance(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            unsigned, signed = root / "unsigned", root / "signed"
            unsigned.write_bytes(b"unsigned" * 80)
            signed.write_bytes(b"signed" * 100)
            args = types.SimpleNamespace(
                serial_port="FAKE",
                wake=True,
                unsigned=unsigned,
                signed=signed,
                install=True,
                leave_mode="auto",
            )
            current = self.status.copy()

            def ready():
                return current.copy()

            def mode(value):
                current["mode"] = value
                return ready()

            def config(_, alternate):
                current["alternate_port"] = alternate
                return ready()

            def upload(binary, token=None, status=None):
                if status is not None:
                    return None
                current["uptime_ms"] = 1
                return {"status": "verified_rebooting"}

            with (
                patch.object(self.bench, "ready", side_effect=ready),
                patch.object(self.bench, "mode", side_effect=mode),
                patch.object(self.bench, "config", side_effect=config),
                patch.object(self.bench, "reset_serial", side_effect=lambda _: ready()),
                patch.object(self.bench, "reject"),
                patch.object(self.bench, "upload", side_effect=upload),
                patch.object(
                    self.bench,
                    "call",
                    return_value={"status": "packet_sent", "boot_confirmed": False},
                ),
                patch.object(hw.time, "sleep"),
                patch("builtins.print"),
            ):
                self.bench.run(args)
            self.assertEqual(len(self.bench.results), 11)
            self.assertEqual(current["mode"], "auto")
            self.assertEqual(current["alternate_port"], 0)

    def test_main_rejects_invalid_arguments_and_restores_on_failure(self):
        with (
            patch.object(sys, "argv", ["hardware_integration.py", "127.0.0.1", "--install"]),
            patch("sys.stderr"),
            self.assertRaises(SystemExit),
        ):
            hw.main()
        fake = Mock()
        fake.run.side_effect = RuntimeError("bench failed")
        with (
            patch.object(sys, "argv", ["hardware_integration.py", "127.0.0.1"]),
            patch.dict(os.environ, {"HOME_AGENT_TOKEN": "test"}),
            patch.object(hw, "Bench", return_value=fake),
            self.assertRaises(RuntimeError),
        ):
            hw.main()
        fake.restore_after_failure.assert_called_once()
