"""Generate a public-key header and sign ESP8266 firmware (RSA/SHA256)."""

import argparse
import json
import os
import struct
import subprocess
from pathlib import Path


def header(public, output):
    key = Path(public).read_text(encoding="ascii")
    if not key.startswith("-----BEGIN PUBLIC KEY-----") or "-----END PUBLIC KEY-----" not in key:
        raise ValueError("Expected PEM public key")
    Path(output).write_text(
        "#pragma once\n#define HOME_OTA_PUBLIC_KEY " + json.dumps(key) + "\n", encoding="ascii"
    )


def sign(private, binary, output):
    data = Path(binary).read_bytes()
    openssl = os.environ.get("OPENSSL", "openssl")
    sig = subprocess.run(
        [openssl, "dgst", "-sha256", "-sign", str(private)],
        input=data,
        stdout=subprocess.PIPE,
        check=True,
    ).stdout
    if len(sig) < 256:
        raise ValueError("Expected RSA key of at least 2048 bits")
    Path(output).write_bytes(data + sig + struct.pack("<I", len(sig)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="command", required=True)
    h = sub.add_parser("header")
    h.add_argument("public")
    h.add_argument("output")
    s = sub.add_parser("sign")
    s.add_argument("private")
    s.add_argument("binary")
    s.add_argument("output")
    a = p.parse_args()
    if a.command == "header":
        header(a.public, a.output)
    else:
        sign(a.private, a.binary, a.output)


if __name__ == "__main__":
    main()
