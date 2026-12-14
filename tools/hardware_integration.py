"""Hardware acceptance for Home Agent 0.3.0 on an already-running PC.
Requires Python 3, optionally pyserial for --serial-port. Does not shut down
the PC, interrupt its network, change router settings, or erase the ESP.
Use the device-specific signed image, not a firmware from a different device.
"""

import argparse
import getpass
import ipaddress
import json
import os
import time
import urllib.error
import urllib.parse
from pathlib import Path

from home_agent import multipart, request


def check(condition, message):
    if not condition:
        raise AssertionError(message)


class Bench:
    def __init__(self, ip, token, expected="0.3.0"):
        self.ip, self.token, self.expected = str(ipaddress.IPv4Address(ip)), token, expected
        self.results = []
        self.original = None

    def call(self, path, data=None, content=None, token=None, timeout=15):
        return request(
            self.ip, self.token if token is None else token, path, data, content, timeout=timeout
        )

    def reject(self, path, status, data=None, content=None, token=None, timeout=15):
        try:
            self.call(path, data, content, token, timeout)
        except urllib.error.HTTPError as e:
            check(e.code == status, f"{path}: expected {status}, got {e.code}")
        else:
            raise AssertionError(f"{path}: expected HTTP {status}")

    def passed(self, label):
        self.results.append(label)
        print("PASS", label, flush=True)

    def ready(self, timeout=90):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                status = self.call("/diagnostics", timeout=3)
                if status.get("version") == self.expected and status.get("online"):
                    return status
            except (OSError, ValueError):
                pass
            time.sleep(2)
        raise RuntimeError("ESP did not return to expected version")

    def mode(self, value):
        # Persistent writes are rate limited. Wait rather than defeat that protection.
        for _ in range(3):
            try:
                s = self.call("/mode?mode=" + value, b"")
                check(s["mode"] == value and s["mode_persisted"], "mode not persisted")
                return s
            except urllib.error.HTTPError as e:
                if e.code != 429:
                    raise
                time.sleep(5.5)
        raise RuntimeError("mode change rate limited")

    def reset_serial(self, port):
        import serial

        before = self.call("/diagnostics")
        if before["uptime_ms"] < 12000:
            time.sleep(12)
            before = self.call("/diagnostics")
        s = serial.Serial(port=None, baudrate=115200, timeout=0.5)
        s.port = port
        s.dtr = False
        s.rts = False
        try:
            s.open()
            s.rts = True
            time.sleep(0.2)
            s.rts = False
            time.sleep(1)
        finally:
            s.close()
        after = self.ready()
        check(after["uptime_ms"] < before["uptime_ms"], "serial reset not confirmed")
        return after

    def config(self, status, alternate):
        data = urllib.parse.urlencode(
            dict(
                ip=status["target_ip"],
                mac=status["target_mac"],
                port=status["port"],
                alternate_port=alternate,
            )
        ).encode()
        for _ in range(3):
            try:
                return self.call("/config", data, "application/x-www-form-urlencoded")
            except urllib.error.HTTPError as e:
                if e.code != 429:
                    raise
                time.sleep(5.5)
        raise RuntimeError("configuration rate limited")

    def upload(self, binary, token=None, status=None):
        body, content = multipart(binary)
        if status is not None:
            return self.reject("/ota", status, body, content, token, timeout=90)
        return self.call("/ota", body, content, token, timeout=120)

    def restore_after_failure(self):
        # Disable automatic wake first; restore the original target if known.
        self.mode("manual")
        if self.original is not None:
            self.config(self.original, self.original["alternate_port"])

    def run(self, args):
        start = self.ready()
        self.original = start.copy()
        check(start["storage_ready"] and start["mode_persisted"], "settings unavailable")
        self.passed("diagnostics/storage")
        self.reject("/health", 401, token="")
        self.reject("/diagnostics", 401, token="bad")
        self.reject("/wake", 401, b"", token="bad")
        self.reject("/mode?mode=auto", 401, b"", token="bad")
        self.reject("/config", 401, b"", token="bad")
        self.reject("/mode?mode=invalid", 400, b"")
        self.passed("authorization and invalid mode")
        self.mode("manual")
        self.reject(
            "/config",
            400,
            b"ip=0.0.0.0&mac=ff%3Aff%3Aff%3Aff%3Aff%3Aff&port=0&alternate_port=0",
            "application/x-www-form-urlencoded",
        )
        alt = 0 if start["alternate_port"] else start["port"]
        s = self.config(start, alt)
        check(
            s["alternate_port"] == alt and s["target_mac"] == start["target_mac"],
            "config did not update",
        )
        if args.serial_port:
            s = self.reset_serial(args.serial_port)
            check(
                s["mode"] == "manual" and s["alternate_port"] == alt and s["mode_persisted"],
                "manual/config not retained",
            )
            self.passed("manual/config persistence and Wi-Fi after serial reset")
        self.config(start, start["alternate_port"])
        self.mode("auto")
        self.reject("/config", 409, b"", "application/x-www-form-urlencoded")
        if args.serial_port:
            s = self.reset_serial(args.serial_port)
            check(
                s["mode"] == "auto"
                and s["mode_persisted"]
                and s["alternate_port"] == start["alternate_port"],
                "auto/config not retained",
            )
            self.passed("automatic mode persistence and Wi-Fi after serial reset")
        self.mode("manual")
        if args.wake:
            time.sleep(3.1)
            s = self.call("/wake", b"")
            check(
                s["status"] == "packet_sent" and not s["boot_confirmed"], "unexpected wake result"
            )
            self.reject("/wake", 429, b"")
            self.passed("manual wake and rate limit")
        if args.unsigned and args.signed:
            check(self.ready()["ota_enabled"], "OTA is disabled")
            unsigned = args.unsigned.read_bytes()
            signed = args.signed.read_bytes()
            # Small invalid upload for auth; no private key in this process.
            self.upload(b"invalid" * 80, token="bad", status=401)
            self.passed("OTA authorization")
            before = self.ready()
            for label, data in [
                ("unsigned", unsigned),
                ("truncated", signed[:-4]),
                ("tampered", signed[:-12] + bytes([signed[-12] ^ 1]) + signed[-11:]),
            ]:
                self.upload(data, status=400)
                after = self.ready()
                check(after["uptime_ms"] >= before["uptime_ms"], f"unexpected reboot after {label}")
                self.passed("OTA rejected " + label)
                before = after
            self.mode("auto")
            if args.install:
                # Wait for uptime to distinguish the reboot from the HTTP response.
                if self.ready()["uptime_ms"] < 12000:
                    time.sleep(12)
                before = self.ready()
                result = self.upload(signed)
                check(result["status"] == "verified_rebooting", "OTA not accepted")
                time.sleep(5)
                after = self.ready()
                check(after["uptime_ms"] < before["uptime_ms"], "OTA reboot not confirmed")
                check(
                    after["mode"] == "auto"
                    and after["mode_persisted"]
                    and after["target_mac"] == start["target_mac"],
                    "OTA lost settings",
                )
                self.passed("signed OTA install, reboot, settings and Wi-Fi")
        self.mode(args.leave_mode)
        s = self.ready()
        check(s["mode"] == args.leave_mode and s["mode_persisted"], "final mode not persisted")
        self.passed("final mode " + args.leave_mode)
        print(json.dumps({"passed": self.results, "final": s}, indent=2), flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ip")
    p.add_argument("--serial-port")
    p.add_argument("--unsigned", type=Path)
    p.add_argument("--signed", type=Path)
    p.add_argument("--install", action="store_true")
    p.add_argument("--wake", action="store_true")
    p.add_argument("--leave-mode", choices=("manual", "auto"), default="manual")
    a = p.parse_args()
    if bool(a.unsigned) != bool(a.signed) or (a.install and not a.signed):
        p.error("provide both --unsigned and --signed; --install requires both")
    token = os.environ.get("HOME_AGENT_TOKEN") or getpass.getpass("API token: ")
    bench = Bench(a.ip, token)
    try:
        bench.run(a)
    except (Exception, KeyboardInterrupt):
        try:
            bench.restore_after_failure()
        except Exception as cleanup_error:
            print(
                "WARNING: could not restore original configuration:",
                type(cleanup_error).__name__,
                flush=True,
            )
        raise


if __name__ == "__main__":
    main()
