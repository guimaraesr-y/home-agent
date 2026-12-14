# Acceptance checklist

## Host checks
- [x] Magic Packet construction and MAC parsing.
- [x] Legacy mode record parsing.
- [x] New record CRC, generation wraparound, torn record fallback.
- [x] Actual SettingsStore logic with fake filesystem: persistence across reconstructed store, partial write/rename failure, fallback, redundant writes skipped.
- [x] Wake policy: manual, unknown, consecutive misses, bounded backoff, failed send vs successful send, repeated retries after 24h, stable recovery, timer wrap.
- [x] Local CLI integration against loopback mock HTTP server: authorization, POST, multipart and redirect refusal.
- [x] RSA signature format and tampered payload rejection using OpenSSL.
- [x] GitHub Actions quality, host and firmware jobs passed on PR #3.
- [x] Host coverage measured for seven core C++ headers, the Agent network module and Python tooling; see coverage.md.
- [x] Regression tests for transient read errors, ambiguous committed writes, invalid MAC parsing, local subnet validation and Wi-Fi timing (SDK fakes).
- [ ] Physical validation of the refactored and corrected firmware candidate; current device still runs the previously validated build.
- [x] Physical API/USB/OTA integration suite (11 checks; see review-0.3.0.md).
- [x] Extended wake recovery tests and hardware runner unit tests.
- [ ] Remaining physical fault-injection and PC boot tests below.

## Physical evidence (0.3.0, 2026-12-14)
- [x] 4 MB backup, verified USB flash, serial selftest and saved Wi-Fi migration.
- [x] Missing/wrong token rejection, invalid mode/config rejection and auto-mode configuration guard.
- [x] Manual/auto mode and changed configuration retained after serial reset, with Wi-Fi reconnection.
- [x] Manual wake request returns packet_sent; immediate repeat returns 429.
- [x] OTA rejects wrong token, unsigned, truncated and tampered images without reboot.
- [x] Valid signed OTA installed; reboot, same network, retained target and persisted automatic mode confirmed.
- [ ] Capture 0.3.0 UDP on the wire; prior firmware packet capture and user-confirmed shutdown wake succeeded.
- [x] Physical power removal/reconnection reported by the user; subsequent authenticated diagnostics confirmed 0.3.0, persisted auto mode, storage ready, Wi-Fi and PC reachable.
- [ ] Delayed router recovery, wrong MAC, wrong-key OTA and interrupted upload.
- [ ] Actual sleep/shutdown wake on 0.3.0 with independent power and a person present (deferred by user; previous firmware shutdown wake confirmed).

## Hardware bench sequence
1. Connect ESP USB, confirm chip ID/4 MB and preserve flash backup. Flash signed-capable firmware without full erase; confirm serial selftest.
2. Provision Wi-Fi or verify saved credentials survive migration. Inspect diagnostics (storage_ready, mode_persisted, target, RSSI, heap, ota_enabled). Wrong/missing token must return 401.
3. Set mode auto and reset ESP, confirm mode auto and same network; repeat manual. Interrupt ESP power while using stable external power to PC; confirm last committed settings and Wi-Fi. Test corrupted inactive slot only on a spare backed-up device.
4. Reserve PC/ESP IP in DHCP; verify ICMP/TCP + ARP identity. Test TCP service unavailable while ICMP responds, wrong MAC, Wi-Fi loss and target IP change. Restore real config manually.
5. In manual mode capture ESP UDP port 9 packet from already-running PC; verify 102-byte payload. Confirm rate limiting and reject invalid config.
6. Simulate unreachable target on controlled LAN (not a random address in use), verify auto retries and capped backoff; reconnect router after delayed boot; verify no auto while Wi-Fi is down. Restore manual and original target.
7. OTA: wrong token, unsigned, wrong key, tampered/truncated files must fail without reboot; valid signed firmware must reboot and report expected version, retained Wi-Fi and retained config. Test interrupted transfer on bench.
8. With ESP independently powered and physical recovery available, test manual and automatic wake from sleep and shutdown separately. Disable Windows Fast Startup if needed. Do not shut down a remotely accessed PC without explicit coordination.

## Launch gate
The USB/OTA integration gate passed. Do not rely on unattended recovery until the remaining physical fault-injection and boot cases pass. Internet remote control is not part of this version.
