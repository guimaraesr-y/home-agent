# Development guidelines
- Keep firmware small and deterministic; isolate pure protocol code for host tests.
- Never commit Wi-Fi credentials, API keys, personal MAC addresses or device tokens.
- No arbitrary remote command execution. Remote actions must be explicitly allowlisted.
- Never flash a device or power off the host without checking the target and test prerequisites.
- Update docs and acceptance criteria with each milestone. Do not claim hardware tests passed without evidence.
- Run the pinned formatters and linters with uv run --locked python tools/quality.py --fix, then uv run --locked python tools/quality.py. Keep Arduino include order and local credentials untouched.
- Keep firmware implementation under firmware/home_agent/src/, grouped by responsibility. Arduino CLI recursively compiles this directory; preserve the sketch root and the private configuration headers. Update the full-path coverage inventory when moving or adding C/C++ sources.
