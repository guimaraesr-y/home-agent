# Review and validation of 0.3.0

## Review findings addressed
- Automatic recovery no longer permanently exhausts attempts; separate retry paths for successful UDP send and local send failure.
- Unknown network/identity observations suppress wake. Stable success is required to reset the incident.
- Local target can be changed through authenticated API, with same-subnet checks and persistent A/B records.
- Wi-Fi recovery no longer opens provisioning merely because the saved router is slow. Runtime FLASH button recovers setup.
- Signed OTA has an explicit trust anchor, bounded staging, authenticated upload and signature verification before reboot.

## Local evidence
- Five C++ test executables built with -Wall -Wextra -Werror on Windows and WSL. Three Python tests cover the CLI over a loopback HTTP mock, multipart body, real RSA signing and tamper rejection.
- One Windows loopback test run had a connection reset; the immediate rerun passed. No network settings changed.
- Final ESP8266 core 3.1.2 build with local public key passed: IROM 396460/1048576, static RAM 33488/80192, IRAM including cache 60559/65536. Binary 434800 bytes; signed binary 435060 bytes. OpenSSL verified the actual firmware signature.
- Clean firmware build without local configuration or public key passed: IROM 350824 bytes. No credentials or local signing material are committed.
- Original flash backup filesystem region (4M2M layout) was entirely erased; USB upgrade subsequently passed.

## Physical integration (2026-12-14)
- The user confirmed an actual automatic wake after Windows shutdown on the previously installed firmware; this is not a 0.3.0 boot test.
- ESP8266EX (4 MB) identified on COM4; initial 921600-baud backup attempt failed with corrupt serial data, retry at 460800 succeeded. Full 4194304-byte backup verified locally before flashing; no full erase.
- USB upload of 434800-byte 0.3.0 verified by esptool, serial selftest passed, Wi-Fi credentials retained.
- Hardware integration runner completed in 123.97 seconds, exit code 0, 11 PASS results:
  1. Diagnostics/storage.
  2. Authorization and invalid mode.
  3. Manual mode/config retention and Wi-Fi after serial reset.
  4. Auto mode retention and Wi-Fi after serial reset.
  5. Manual wake and rate limit.
  6. OTA authorization.
  7. Unsigned OTA rejection.
  8. Truncated OTA rejection.
  9. Tampered OTA rejection.
  10. Signed OTA install, reboot, retained settings and Wi-Fi.
  11. Final persisted automatic mode.
- Final hardware diagnostics: 0.3.0, online, auto, mode_persisted=true, storage_ready=true, ota_enabled=true, 36776 bytes free heap, RSSI -47 dBm. PC observation was unknown just after reboot; a fresh status check is separate.
- Added a dedicated recovery regression suite (six C++ executables total), reusable hardware integration CLI, and five host unit tests for the CLI's validation, retry, encoding and failure cleanup. Physical execution predates the extra failure-cleanup improvement; firmware unchanged.

## Remaining launch gates
Delayed router recovery, real ICMP/ARP failure behavior, wrong-key OTA and interrupted upload, and actual 0.3.0 PC wake need coordinated bench tests. The user deferred the PC shutdown test; the previous firmware woke the PC successfully. See acceptance.md. Hosted CI results must be checked separately. No cloud control, TLS, anti-rollback or boot-health rollback is included. DHCP reservation remains necessary; automatic MAC-to-IP discovery is not implemented. A valid older settings record can restore an earlier mode after corruption. The mock filesystem tests validate application logic, not physical flash behavior. Keep USB recovery available.

## Follow-up: independent power
The user unplugged the ESP from the PC and powered it from the wall. Subsequent authenticated diagnostics confirmed version 0.3.0, mode=auto, mode_persisted=true, storage_ready=true, ota_enabled=true, pc_observation=reachable, state=online, no send failures, RSSI -52 dBm and 36696 bytes free heap. This confirms configuration retention after the user-reported physical power cycle, not a new actual PC wake. No PC shutdown or repeat OTA was necessary; OTA installation and rejection tests passed in the preceding physical integration.

## Code quality follow-up
Pinned clang-format 19.1.7, cpplint 2.0.0 and Ruff 0.11.13; tracked source formatting and lint passed locally. Six C++ suites and eight Python tests passed on both Windows and WSL. Clean and locally configured firmware builds passed; OpenSSL verified the signed build. The locally configured 434800-byte binary was byte-for-byte identical to the previous physically tested 0.3.0 binary (SHA-256 1820efffd6b80f2910186c4027850ea61c2f38d324928bb039b0bb7afdd7e058). No additional flash/OTA or PC shutdown was needed. A CI quality job now runs the pinned checks. Hosted CI results remain separate from local results.

## Python tooling migration
The project now uses uv with a committed lockfile and optional hardware dependency group. See development.md for reproducible commands. No firmware source or installed firmware changed in this documentation cycle.

## Readability and coverage follow-up
The PR #3 hosted jobs (quality, host, firmware) all passed. The follow-up enforces blank lines between C++ definitions via clang-format and checks the rule on headers and Arduino sketches. Host suites now exercise storage fault injection, OTA state transitions, ICMP reply validation and cleanup, plus Python CLI and simulated acceptance. Windows instrumentation measured 326/326 C++ lines, 40/40 functions, 338/379 branches and 94% combined Python coverage (baseline 28%). See coverage.md for scope and gates; hardware sketch/SDK and real network/flash behavior are not included in those percentages.

## Modular firmware follow-up
The sketch delegates to a single Agent instance. SDK-facing code is split into lifecycle, network, monitor, settings and HTTP translation units. Clang-format and the additional block-spacing checker pass; the latter has tests for internal guards, raw literals, comments and continued lines. Windows host tests passed (11 C++ suites, 29 Python tests), with 328/328 instrumented C++ lines, 338/379 branches and 95% combined Python coverage. Configured ESP8266 build passed (397644 bytes IROM, 33484 static RAM, 60559 IRAM including cache). This structural change is not byte-identical to the installed firmware; no physical update was performed.
