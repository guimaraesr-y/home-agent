# Architecture / roadmap

## Firmware modules

The sketch root contains the Arduino entry point and the user-facing configuration
headers. All implementation files live in src/, which Arduino CLI compiles
recursively. The Agent instance owns the SDK objects and runtime state.

| Directory | Responsibility |
| --- | --- |
| home_agent.ino | Arduino setup/loop delegation |
| src/core/ | Agent ownership, initialization and cooperative scheduling |
| src/config/ | Compile-time configuration and safe defaults |
| src/api/ | Local HTTP API, authorization, diagnostics and OTA routes |
| src/network/ | Wi-Fi, provisioning, setup button and connection lifecycle |
| src/monitor/ | PC availability probes, ICMP/TCP and ARP identity |
| src/storage/ | Persistent settings, migration, CRC and redundant records |
| src/wake/ | Wake-on-LAN packet and recovery policy |
| src/cloud/ | Optional outbound HTTPS telemetry and retry policy |
| src/ota/ | Authenticated signed firmware staging and update |

The private config.local.h and ota_public.local.h stay at the sketch root;
existing device configuration, signing commands and flash layout do not change.
Protocol, policy, storage and OTA primitives remain independently host-tested.
The firmware compile validates all translation units. See [coverage](coverage.md)
for the difference between host and SDK coverage.

## Local firmware 0.3.0
- ESP8266 Arduino core 3.1.2; WiFiManager 2.0.17; 4MB/2MB LittleFS flash layout.
- Station with capped 5–60 s reconnect backoff. Saved credentials avoid starting a setup portal when the router is temporarily unavailable. First setup and runtime GPIO0 long press open a password-protected, time-limited nonblocking portal. No automatic wake while disconnected or provisioning.
- ICMP echo and up to two configurable TCP ports, with local subnet validation and ARP identity check. ARP cache alone is not proof of reachability; positive probes without matching identity or with a mismatch are unknown. Reserve DHCP addresses. MAC discovery across changing IPs is not implemented.
- Wake policy uses unsigned elapsed-time arithmetic, three consecutive misses and three successes. Success and send failure counters have independent retry paths. At most 15 min between continued valid automatic retries; failures use 15/30/60 s backoff. No remote shell.
- SettingsStore uses LittleFS A/B files, CRC32, wrap-safe generation, readback, and writes the inactive slot first. A partially written temp file is never loaded. After an uncertain rename/readback, both slots are re-read before acknowledging another save. I/O errors fail closed and do not trigger automatic fallback writes. One corrupt record falls back to the older valid record (which may contain a previous auto/manual choice); both invalid records fail to manual. EEPROM is read only for first migration. Filesystem is initialized only when the entire configured region is erased; recovery from unknown/nonempty damaged FS requires physical backup and deliberate recovery. No periodic flash writes.
- Bearer-authenticated local HTTP API; no TLS. POST /config requires manual and a same-subnet target. GET /diagnostics includes status and resource usage, never tokens or Wi-Fi passwords.
- OTA stages a bounded multipart firmware file in LittleFS, verifies RSA/SHA-256 using the core Updater, and reboots only after verification. Requires a compiled trust anchor, authentication, filesystem and sufficient space. No filesystem update route, no anti-rollback or health-based firmware rollback. A complete verified update may still fail to boot; USB recovery is required.
- Monitor and HTTP run cooperatively. ICMP/TCP checks and firmware writes are bounded but synchronous; OTA can temporarily delay monitoring.

## Remote control (planned)
Cloudflare Worker and per-device Durable Object for serialized command state; outbound HTTPS with certificate validation, individual credentials, unique IDs, expiry, allowlist, acknowledgement, bounded retries and audit. Distinguish packet_sent from boot_confirmed. No deployment.

## Clients (planned)
Dashboard, authenticated MCP tools and Desktop Agent integration. Local CLI already implemented.

## Hardware
Independent power, 2.4GHz and wired Ethernet for the PC. BIOS Wake-on-LAN and Windows energy settings must support waking from the desired state. ESP is a microcontroller, not Linux.
