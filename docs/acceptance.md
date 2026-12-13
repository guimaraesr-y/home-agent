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
