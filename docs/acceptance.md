# Acceptance checklist

- [ ] Confirm chip, board and flash capacity; preserve existing firmware if needed.
- [ ] Compile firmware for confirmed board.
- [ ] Configure Wi-Fi and unique token without committing secrets.
- [ ] GET /health authorized succeeds; missing/wrong credentials rejected.
- [ ] POST /wake sends exactly 102 bytes to UDP port 9 and validates target.
- [ ] Rate limit and reconnect behavior validated.
- [ ] Capture packet from ESP on PC with Wireshark.
- [ ] Confirm real wake from sleep and shutdown separately with independent power and physical recovery available.
- [ ] Verify command authentication, expiry, revocation and replay handling before enabling cloud control.

- [x] Host tests for bounded wake policy: default manual, consecutive misses, cooldown, max retries, recovery and timer rollover.
- [ ] Verify TCP endpoint is reachable from ESP and reserve PC IP in DHCP.
- [ ] Validate mode changes and automatic packet transmission against a controlled unreachable endpoint before powering off the PC.

- [ ] On hardware, set auto, reset ESP and confirm auto; repeat for manual and verify after power loss.
- [ ] Confirm persistent mode updates do not erase saved Wi-Fi configuration.
