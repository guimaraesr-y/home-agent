# Runtime review after modularization

Reviewed the main firmware, persistence primitives, OTA flow, local CLI and test
tooling. PR #5 separates the SDK-facing code without intentional functional
changes; the fixes below are intentionally isolated.

| Severity | Finding | Fix |
| --- | --- | --- |
| High | A save can rename a new settings file and then fail readback. The cached previous record can make a subsequent request appear persisted without checking the newer file. | Mark storage uncertain before changing a durable slot; reconcile both slots before another acknowledgement. Refuse I/O errors and short reads, avoid fallback writes during ambiguous boot recovery. |
| High | A stale loop timestamp can be older than portalStart/lastReconnect after a blocking Wi-Fi operation. Unsigned subtraction then appears to exceed the timeout. | Sample millis after the relevant operation. Preserve unsigned wraparound semantics. |
| Medium | parseMac mutates its destination even when validation fails; compiled defaults ignored the failure. | Parse transactionally and explicitly reject a malformed compiled MAC. |
| Medium | Manual wake checked a syntactically valid target without revalidating the currently connected subnet. | Require current local subnet and reject gateway, network, broadcast and self addresses; invalid monitor returns 409. |

## Tests

- Regression reproduces a rename followed by failed readback, a cached manual
  retry, subsequent recovery, and short reads.
- Malformed MACs leave the destination unchanged; local target validation covers
  foreign subnet, invalid mask, gateway, self, network and broadcast.
- The actual network translation unit runs on a fake Arduino clock and SDK:
  long press, fresh timeout, expiry, reconnect backoff/cap, successful portal,
  service teardown, and 32-bit rollover.
- Production ESP8266 compilation and existing coverage gates are mandatory.

## Local validation

- Quality checks passed (C++ formatting/lint and Python lint/format).
- 12 C++ host suites and 29 Python tests passed.
- C++ coverage: 431/431 lines, 54/54 functions, 422/468 branches (90.2%).
- Python combined coverage: 95%.
- ESP8266 core 3.1.2 build passed: static RAM 33484/80192, IRAM 60559/65536, flash code 397948/1048576.

## Remaining risk

The hardware sketch, API wiring, monitor and settings orchestration are not
fully host-instrumented. SDK fakes are not physical fault injection. The earlier
0.3.0 OTA and power-cycle evidence applies to the previously installed binary,
not this modularized candidate. No new physical update, router interruption or
PC shutdown has been performed. Real flash I/O errors where the filesystem
cannot distinguish missing files from an inaccessible directory remain an SDK
limitation. Existing anti-rollback/TLS limitations are unchanged.

## Directory layout follow-up

PR #6 passed all six hosted checks and was merged at 89b4896. The next structural change groups the implementation under the Arduino src/ tree. Existing configuration and signing header paths are preserved. Local coverage was unchanged (431 lines, 54 functions and 422/468 branches covered; 95% Python combined coverage). No hardware update was performed.
