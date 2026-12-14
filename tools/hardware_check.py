"""Non-destructive hardware smoke check; does not shut down the computer."""

import argparse
import getpass
import os
import urllib.error

from home_agent import request


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ip")
    p.add_argument("--wake", action="store_true", help="Send one real Magic Packet")
    a = p.parse_args()
    token = os.environ.get("HOME_AGENT_TOKEN") or getpass.getpass("API token: ")
    for bad in ("", "invalid-test-token"):
        try:
            request(a.ip, bad, "/health")
        except urllib.error.HTTPError as e:
            assert e.code == 401, e.code
        else:
            raise RuntimeError("Unauthenticated health accepted")
    status = request(a.ip, token, "/diagnostics")
    assert status["version"] == "0.3.0" and status["online"]
    assert status["storage_ready"] and status["mode_persisted"]
    print("AUTH AND DIAGNOSTICS PASS", status["mode"], status["state"])
    if a.wake:
        result = request(a.ip, token, "/wake", b"")
        assert result["status"] == "packet_sent" and not result["boot_confirmed"]
        print("WAKE API PASS; capture UDP independently")


if __name__ == "__main__":
    main()
