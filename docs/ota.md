# Authenticated signed firmware update

Only use this on a trusted LAN; local HTTP is not encrypted. No port forwarding.

## Initial trust anchor (USB)
Generate one RSA key pair on a trusted development computer. Store the private key in a secure local location (for example .local/signing/ inside the checkout, explicitly ignored by Git) and restrict its filesystem permissions; back it up securely. Reuse the existing key pair; never regenerate over existing files. Never distribute or commit it. The public key is not secret, but the generated device-specific header is ignored by Git.

```sh
mkdir -p .local/signing
# Only for a new installation with no existing key pair:
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048 -out .local/signing/ota-private.pem
openssl pkey -in .local/signing/ota-private.pem -pubout -out .local/signing/ota-public.pem
uv run --locked --no-dev python tools/ota.py header .local/signing/ota-public.pem firmware/home_agent/ota_public.local.h
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --output-dir build firmware/home_agent
```

Install this first trusted firmware by USB, without full flash erase. Verify GET /diagnostics reports ota_enabled=true. On Windows, OpenSSL can be provided by Git for Windows; set OPENSSL or PATH if needed. Generated local signing material is not a production signing service.

## Subsequent updates
Keep the same public key and device-specific config when building an update. Do not publish the customized image because it may contain device credentials.
```sh
uv run --locked --no-dev python tools/ota.py sign .local/signing/ota-private.pem build/home_agent.ino.bin build/home-agent-signed.bin
uv run --locked --no-dev python tools/home_agent.py IP_ESP ota build/home-agent-signed.bin
```

The signed format is binary + RSA/SHA-256 signature + little-endian uint32 signature length, compatible with the pinned core. Only the multipart field firmware is accepted. Up to 900,000 bytes, constrained additionally by available staging and sketch space. The firmware checks the Bearer token before writing upload data; the core verifies the signature before scheduling reboot. A wrong token, malformed/truncated upload or invalid signature must not install a firmware. The response verified_rebooting is not proof of a healthy boot; re-query diagnostics.

## Limits / recovery
- No TLS, anti-rollback, firmware boot-health rollback or cloud update channel.
- Interrupted transfer should leave current firmware intact; interrupted flash copy/failed new image may require USB recovery.
- Key rotation currently requires a trusted signed replacement image or physical USB update. A lost private key prevents signing further updates until replaced.
- Do not upgrade flash layout over OTA or erase filesystem. Test unsigned/tampered image rejection and persistence after reboot on a bench-powered ESP before relying on OTA.
