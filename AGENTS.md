# Development guidelines
- Keep firmware small and deterministic; isolate pure protocol code for host tests.
- Never commit Wi-Fi credentials, API keys, personal MAC addresses or device tokens.
- No arbitrary remote command execution. Remote actions must be explicitly allowlisted.
- Never flash a device or power off the host without checking the target and test prerequisites.
- Update docs and acceptance criteria with each milestone. Do not claim hardware tests passed without evidence.
- Run the pinned formatters and linters with python tools/quality.py --fix, then python tools/quality.py. Keep Arduino include order and local credentials untouched.
