"""Host-only tests for the hardware acceptance runner."""

import io
import sys
import unittest
import urllib.parse
from pathlib import Path
from unittest.mock import patch
from urllib.error import HTTPError

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from hardware_integration import Bench


def http_error(code):
    return HTTPError("http://127.0.0.1/test", code, "test", {}, io.BytesIO(b"{}"))


class BenchTests(unittest.TestCase):
    def setUp(self):
        self.bench = Bench("127.0.0.1", "test-token")

    def test_reject_requires_expected_status(self):
        with patch.object(self.bench, "call", side_effect=http_error(401)):
            self.bench.reject("/health", 401)
            with self.assertRaises(AssertionError):
                self.bench.reject("/health", 403)
        with patch.object(self.bench, "call", return_value={}):
            with self.assertRaises(AssertionError):
                self.bench.reject("/health", 401)

    def test_mode_retries_rate_limit(self):
        with patch.object(
            self.bench,
            "call",
            side_effect=[http_error(429), {"mode": "auto", "mode_persisted": True}],
        ) as call:
            with patch("hardware_integration.time.sleep") as sleep:
                self.assertEqual(self.bench.mode("auto")["mode"], "auto")
            sleep.assert_called_once_with(5.5)
            self.assertEqual(call.call_count, 2)

    def test_mode_rejects_unpersisted_setting(self):
        with patch.object(
            self.bench, "call", return_value={"mode": "auto", "mode_persisted": False}
        ):
            with self.assertRaises(AssertionError):
                self.bench.mode("auto")

    def test_restore_original_configuration(self):
        self.bench.original = {
            "target_ip": "192.168.1.10",
            "target_mac": "02:00:00:00:00:10",
            "port": 445,
            "alternate_port": 0,
        }
        with patch.object(self.bench, "mode") as mode, patch.object(self.bench, "config") as config:
            self.bench.restore_after_failure()
            mode.assert_called_once_with("manual")
            config.assert_called_once_with(self.bench.original, 0)

    def test_configuration_encoding_and_retry(self):
        status = {"target_ip": "192.168.1.10", "target_mac": "02:00:00:00:00:10", "port": 445}
        with patch.object(
            self.bench, "call", side_effect=[http_error(429), {"alternate_port": 80}]
        ) as call:
            with patch("hardware_integration.time.sleep"):
                self.assertEqual(self.bench.config(status, 80)["alternate_port"], 80)
            path, body, content = call.call_args.args
            self.assertEqual(path, "/config")
            self.assertEqual(content, "application/x-www-form-urlencoded")
            self.assertEqual(
                urllib.parse.parse_qs(body.decode()),
                {
                    "ip": ["192.168.1.10"],
                    "mac": ["02:00:00:00:00:10"],
                    "port": ["445"],
                    "alternate_port": ["80"],
                },
            )


if __name__ == "__main__":
    unittest.main()
