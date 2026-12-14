"""Local Home Agent CLI. Never expose the ESP HTTP API to the internet."""

import argparse
import getpass
import ipaddress
import json
import os
import secrets
import urllib.parse
import urllib.request
from pathlib import Path


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def request(ip, token, route, data=None, content_type=None, *, port=80, timeout=90):
    # Accept numeric IPv4 LAN destinations only; never forward credentials via proxies/redirects.
    address = ipaddress.IPv4Address(ip)
    if (
        not (address.is_private or address.is_link_local)
        or address.is_multicast
        or address.is_unspecified
    ):
        raise ValueError("Expected private IPv4 address")
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
    headers = {"Authorization": "Bearer " + token}
    if content_type:
        headers["Content-Type"] = content_type
    if not 1 <= port <= 65535:
        raise ValueError("Invalid port")
    req = urllib.request.Request(f"http://{address}:{port}" + route, data=data, headers=headers)
    with opener.open(req, timeout=timeout) as response:
        return json.load(response)


def multipart(binary):
    boundary = secrets.token_hex(24)
    body = (
        (
            f'--{boundary}\r\nContent-Disposition: form-data; name="firmware"; filename="firmware.bin"\r\n'
            "Content-Type: application/octet-stream\r\n\r\n"
        ).encode()
        + binary
        + f"\r\n--{boundary}--\r\n".encode()
    )
    return body, "multipart/form-data; boundary=" + boundary


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ip")
    sub = p.add_subparsers(dest="command", required=True)
    sub.add_parser("health")
    sub.add_parser("diagnostics")
    sub.add_parser("wake")
    mode = sub.add_parser("mode")
    mode.add_argument("mode", choices=["manual", "auto"])
    c = sub.add_parser("config")
    c.add_argument("target_ip")
    c.add_argument("mac")
    c.add_argument("port", type=int)
    c.add_argument("--alternate-port", type=int, default=0)
    o = sub.add_parser("ota")
    o.add_argument("signed_binary", type=Path)
    a = p.parse_args()
    token = os.environ.get("HOME_AGENT_TOKEN") or getpass.getpass("API token: ")
    if a.command in ("health", "diagnostics"):
        result = request(a.ip, token, "/" + a.command)
    elif a.command == "wake":
        result = request(a.ip, token, "/wake", b"")
    elif a.command == "mode":
        result = request(a.ip, token, "/mode?mode=" + a.mode, b"")
    elif a.command == "config":
        data = urllib.parse.urlencode(
            dict(ip=a.target_ip, mac=a.mac, port=a.port, alternate_port=a.alternate_port)
        ).encode()
        result = request(a.ip, token, "/config", data, "application/x-www-form-urlencoded")
    else:
        data, ctype = multipart(a.signed_binary.read_bytes())
        result = request(a.ip, token, "/ota", data, ctype)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
