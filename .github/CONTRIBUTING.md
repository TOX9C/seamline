# Contributing to Seamline

Thanks for your interest in contributing to **Seamline**! Bug reports, feature ideas, documentation fixes, and code improvements are all welcome.

## Before Opening an Issue

1. Try the latest [continuous build](https://github.com/TOX9C/seamline/releases) — many fixes land there first.
2. Search [existing issues](https://github.com/TOX9C/seamline/issues) to avoid duplicates.
3. Copy your version details using **Help → About → Copy version info** so OS, Qt version, and CI build info are included automatically.

## Development Setup

- See [docs/dev/build.md](../docs/dev/build.md) for CMake, Qt 6, and platform build instructions.
- On macOS, native builds include the embedded Kanata engine (requires a recent stable Rust toolchain, or pass `-DSEAMLINE_KANATA=OFF` to omit it).
- Check the feature design notes in [docs/fork/](../docs/fork/) before changing split-display routing, Game Lock, audio/microphone streaming, or Kanata key handling.

## Quality Checks

Continuous Integration verifies:

- **REUSE license compliance** (`REUSE.toml` and SPDX headers on new files)
- **clang-format** code formatting
- **Unit tests** on Windows x64 and macOS arm64
- **Clean working tree** after build (regenerate Qt translation catalogs if UI strings change)

## Security

Please report security vulnerabilities privately via [GitHub Security Advisories](https://github.com/TOX9C/seamline/security/advisories/new) rather than opening a public issue. See [docs/Security.md](../docs/Security.md) for details.
