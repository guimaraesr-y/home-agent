# Architecture / roadmap

## 1. Local firmware
Wi-Fi station; local authenticated HTTP API; target MAC allowlisted by configuration; UDP directed broadcast to port 9. No arbitrary shell. Current implementation uses a local header excluded from Git. Browser provisioning via WiFiManager uses a password-protected AP with a five-minute setup window. Automatic wake is opt-in and probes a configured TCP endpoint; lack of response is only a reachability observation. Runtime mode changes persist in emulated EEPROM using a validated record. Corrupt records fail closed except erased flash, which uses the explicit build default. Flash writes only occur when necessary.

## 2. Remote control
Cloudflare Worker HTTP API and per-device Durable Object for serialized command state. ESP initiates outbound HTTPS with certificate validation and separate device credentials. Poll interval initially 15 seconds, backoff and jitter on errors; tune after measuring quotas. Commands include unique IDs, expiry, action allowlist, acknowledgement and bounded retries. Treat packet_sent and boot_confirmed separately. Device token revocation, operator authentication and audit logs. No deployment yet.

## 3. Clients
Dashboard and CLI, then authenticated MCP tools agent_status, pc_wake, pc_status. Integrate existing desktop agent readiness independently of WOL. OTA only after signed image verification and flash layout confirmation.

## 4. Hardware
ESP8266 is a microcontroller, not Linux. No arbitrary programs; add compiled capabilities. External USB power and stable 2.4 GHz network. Confirm board/flash before uploading. Avoid recording secrets in the repository.
