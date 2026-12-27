# AGENTS.md

React Native on the desktop, drawn by Rune. The plan is in `docs/plans/rune-bridge.md`.

## Public repo

- Never commit secrets, host or network names, personal details, names of private projects or
  paths from a developer's machine. Use made-up data in fixtures and screenshots, and paths
  relative to the repo root.
- Design CI and automation to resist attack, including from untrusted pull requests.
- Third-party code and assets need their notice in `NOTICE`.

## Rules

- Use Rune as released upstream, pinned to a revision. Do not patch or fork it without the
  owner's agreement; record what it cannot do.
- Test apps in a private headless compositor, never on the developer's desktop.

## Build and check

- `scripts/build.sh`, then `python3 test/smoke.py`. The README lists what they need.
- Rust: `cargo fmt` and `cargo clippy -- -D warnings` in `rune/`.

