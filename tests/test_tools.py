import json
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from urllib.error import HTTPError

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import home_agent
import ota


class ToolsTest(unittest.TestCase):
    def test_multipart(self):
        data, content = home_agent.multipart(b"hello\x00")
        boundary = content.split("boundary=")[1].encode()
        self.assertIn(b'name="firmware"', data)
        self.assertIn(b"hello\x00\r\n--" + boundary + b"--", data)

    def test_local_http_integration(self):
        received = []

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_GET(self):
                self.handle_request()

            def do_POST(self):
                self.handle_request()

            def handle_request(self):
                received.append(
                    (
                        self.command,
                        self.path,
                        self.headers.get("Authorization"),
                        self.rfile.read(int(self.headers.get("Content-Length", 0))),
                    )
                )
                if self.headers.get("Authorization") != "Bearer test-token":
                    self.send_response(401)
                    self.end_headers()
                    return
                if self.path == "/redirect":
                    self.send_response(302)
                    self.send_header("Location", "/health")
                    self.end_headers()
                    return
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.end_headers()
                self.wfile.write(json.dumps({"path": self.path}).encode())

        with HTTPServer(("127.0.0.1", 0), Handler) as server:
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            port = server.server_port
            try:
                with self.assertRaises(HTTPError) as error:
                    home_agent.request("127.0.0.1", "bad", "/health", port=port)
                self.assertEqual(error.exception.code, 401)
                self.assertEqual(
                    home_agent.request("127.0.0.1", "test-token", "/health", port=port)["path"],
                    "/health",
                )
                home_agent.request("127.0.0.1", "test-token", "/mode?mode=auto", b"", port=port)
                self.assertEqual(received[-1][:2], ("POST", "/mode?mode=auto"))
                data, ctype = home_agent.multipart(b"firmware")
                home_agent.request("127.0.0.1", "test-token", "/ota", data, ctype, port=port)
                self.assertEqual(received[-1][3], data)
                before = len(received)
                with self.assertRaises(HTTPError) as error:
                    home_agent.request("127.0.0.1", "test-token", "/redirect", port=port)
                self.assertEqual(error.exception.code, 302)
                self.assertEqual(len(received), before + 1)
            finally:
                server.shutdown()
                thread.join()

    @unittest.skipUnless(shutil.which("openssl"), "OpenSSL unavailable")
    def test_signed_binary_and_tamper(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)
            key = p / "key"
            pub = p / "pub"
            binary = p / "bin"
            signed = p / "signed"
            subprocess.run(
                [
                    "openssl",
                    "genpkey",
                    "-algorithm",
                    "RSA",
                    "-pkeyopt",
                    "rsa_keygen_bits:2048",
                    "-out",
                    str(key),
                ],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            subprocess.run(
                ["openssl", "pkey", "-in", str(key), "-pubout", "-out", str(pub)], check=True
            )
            binary.write_bytes(b"firmware test")
            ota.header(pub, p / "header.h")
            ota.sign(key, binary, signed)
            b = signed.read_bytes()
            n = struct.unpack("<I", b[-4:])[0]
            self.assertEqual(n, 256)
            self.assertEqual(b[: -n - 4], binary.read_bytes())
            (p / "sig").write_bytes(b[-n - 4 : -4])
            cmd = [
                "openssl",
                "dgst",
                "-sha256",
                "-verify",
                str(pub),
                "-signature",
                str(p / "sig"),
                str(binary),
            ]
            self.assertEqual(subprocess.run(cmd, stdout=subprocess.DEVNULL).returncode, 0)
            binary.write_bytes(b"tampered")
            self.assertNotEqual(
                subprocess.run(
                    cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
                ).returncode,
                0,
            )


if __name__ == "__main__":
    unittest.main()
