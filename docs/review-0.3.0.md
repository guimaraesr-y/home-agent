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
Physical power interruption (as opposed to serial reset), delayed router recovery, real ICMP/ARP failure behavior, wrong-key OTA and interrupted upload, and actual 0.3.0 PC wake need coordinated bench tests. See acceptance.md. Hosted CI results must be checked separately. No cloud control, TLS, anti-rollback or boot-health rollback is included. DHCP reservation remains necessary; automatic MAC-to-IP discovery is not implemented. A valid older settings record can restore an earlier mode after corruption. The mock filesystem tests validate application logic, not physical flash behavior. Keep USB recovery available.
