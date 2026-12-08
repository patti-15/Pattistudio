# Project Status

- Version: 0.1.0-dev (pre-Alpha)
- Sprint: 1 (Alpha 0.1), started 2026-12-08
- Team: one Claude session holds Lead, UI and Effects roles (owner instruction 2026-12-08)
- Architecture: Shotcut fork (Qt 6 + MLT) — ADR-0001 accepted
- Upstream base: Shotcut `5364ad6b` (2026-12-05) in `app/`
- Build status: Windows CI green (run 48065684554): build, 8/8 unit tests, 8/8 engine checks, launch smoke test
- Latest integration commit: branch `claude/project-thread-b1qin0` (PR to `main` pending review)

## Completed (verified)
- Foundation research, ADR-0001 (owner approved).
- MLT engine baseline on Linux: 1080p60 export, exact trims, dissolve, text, transparent PNG, A/V, non-destructive (8/8 checks).
- Documentation set.

- Windows CI + portable package; Windows MLT inventory; Patti’studio logo.

## In progress / review
- CORE-002 rebrand, UI-001 presets, UI-003 strings: built, waiting for the owner's first launch.

## Known critical issues
- Shotcut master cannot be built on Ubuntu 24.04 (Qt 6.4); Linux dev builds need Qt ≥ 6.8.
- AI API key stored in plain QSettings upstream (AI-001).
- Windows build lacks LADSPA swh audio filters, OpenCV motion tracker and movit GPU effects (MSYS2 MLT build) — CORE-004.

## Blockers
See `BLOCKERS.md`.

## Next priorities
1. Green Windows CI; owner runs the portable build on the reference PC.
2. UI-001 home screen with project presets; RENDER-001 export defaults.
3. TEST-003 real-video acceptance run; fix critical issues.
