# Architecture / roadmap

## 1. Local firmware
Wi-Fi station; local authenticated HTTP API; target MAC allowlisted by configuration; UDP directed broadcast to port 9. No arbitrary shell. Current implementation uses a local header excluded from Git. Browser-based provisioning is the next step: physically initiated, time-limited, protected setup AP with unique setup credentials and no secrets logged.

## 2. Remote control
Cloudflare Worker HTTP API and per-device Durable Object for serialized command state. ESP initiates outbound HTTPS with certificate validation and separate device credentials. Poll interval initially 15 seconds, backoff and jitter on errors; tune after measuring quotas. Commands include unique IDs, expiry, action allowlist, acknowledgement and bounded retries. Treat packet_sent and boot_confirmed separately. Device token revocation, operator authentication and audit logs. No deployment yet.

## 3. Clients
Dashboard and CLI, then authenticated MCP tools agent_status, pc_wake, pc_status. Integrate existing desktop agent readiness independently of WOL. OTA only after signed image verification and flash layout confirmation.

## 4. Hardware
ESP8266 is a microcontroller, not Linux. No arbitrary programs; add compiled capabilities. External USB power and stable 2.4 GHz network. Confirm board/flash before uploading. Avoid recording secrets in the repository.
