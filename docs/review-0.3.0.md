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
- Original flash backup filesystem region (4M2M layout) was entirely erased; no physical upgrade has been attempted in this cycle.

## Remaining launch gates
USB attachment and hardware testing are required for Wi-Fi recovery, ICMP/ARP behavior, LittleFS power-loss recovery, mode persistence, OTA rejection/installation and actual PC boot. See acceptance.md. Hosted CI results must be checked separately. No cloud control, TLS, anti-rollback or boot-health rollback is included. DHCP reservation remains necessary; automatic MAC-to-IP discovery is not implemented. A valid older settings record can restore an earlier mode after corruption. The mock filesystem tests validate application logic, not physical flash behavior. Keep USB recovery available.
