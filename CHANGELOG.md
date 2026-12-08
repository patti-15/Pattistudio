# Changelog

All notable changes to Patti’studio. Format: Keep a Changelog. Versions follow the roadmap (0.1 = Alpha).

## [Unreleased]

### Added
- Repository structure, project rules (`AGENTS.md`, `CLAUDE.md`) and design/architecture/research/test documentation.
- Technical foundation decision ADR-0001: fork of Shotcut (Qt 6 + MLT).
- Shotcut upstream imported at `app/` (commit `5364ad6b`, 2026-12-05) with `git subtree --squash`.
- Branding: display name “Patti’studio”, technical id `pattistudio` (executable, settings, AppData).
- Windows CI build (MSYS2 UCRT64) producing a portable folder artifact.
- Engine render test `tests/engine/test_render_pipeline.py`.

### Changed
- Online upgrade check disabled at compile time (`SHOTCUT_NOUPGRADE`); updates are manual.
