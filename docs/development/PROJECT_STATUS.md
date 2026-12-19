# Project Status

> Current release evidence is in [HANDOFF 8u](../../HANDOFF.md). See the
> [ecosystem preview](../ecosystem/MASTER_ECOSYSTEM.md) for independent builds.

- Public release 0.1.339 includes shared images, proxy retiming and recovery
  fixes. Both Windows runs passed, including 18 desktop and 10 unit tests.
- Release 0.1.335 includes the first-edit fixes and grouped effects.
- Video release 0.1.321 includes Scoreboard and Properties keyframes.
- Release 0.1.330 ships the redesigned Hub and Pattimage Windows previews.
  Eight tests, the isolated launch test and two frozen self-tests passed. Interactive video regression
  and the owner's production art review remain open.
- Sprint: 1 (Alpha 0.1), started 2026-12-08
- Team: one Claude session holds Lead, UI and Effects roles (owner instruction 2026-12-08)
- Architecture: Shotcut fork (Qt 6 + MLT) — ADR-0001 accepted
- Upstream base: Shotcut `5364ad6b` (2026-12-05) in `app/`
- Windows CI passed, run 49432007046, 2026-12-15.
- Latest integration commit: branch `claude/project-thread-b1qin0` (PR to `main` pending review)

## Completed (verified)
- Foundation research, ADR-0001 (owner approved).
- MLT engine baseline on Linux: 1080p60 export, exact trims, dissolve, text, transparent PNG, A/V, non-destructive (8/8 checks).
- Documentation set.

- Windows CI + portable package; Windows MLT inventory; Patti’studio logo.

## In progress / review
- CORE-002 rebrand, UI-001 presets, UI-003 strings: built; owner has launched a portable build.
- UI-002 (owner feedback 2026-12-08): uncluttered Premiere/CapCut-like default layout, collapsible side panels
  (Shift+F7/F8/F9), Keyframes opens on use, quiet gray title pills, compact track heads. Verified with Windows CI
  screenshots; owner review pending.
- UI-002 revision (owner references 2026-12-09, Premiere Home / Edit / Effect Controls): Premiere layout
- TIMELINE-002 (2026-12-09): Selection, Razor, Track Select Forward, Hand and Zoom tools; Program monitor playback resolution Full / 1/2 / 1/4 / 1/8. All verified by Windows CI screenshots.
  (layout version 5), Premiere-like Home, Timeline panel locked (right-click title > Unlock Panel),
  drag a clip above/below to add a track, Unlink Audio in the clip menu, Speed shows "1 x", quick effects
  (Motion, Opacity, Crop, Basic 3D), Source/Program tabs, meter beside the timeline. Each verified by a
  Windows CI screenshot; owner review pending. FX-003 Basic 3D: engine test green on Windows.
- RENDER-001..004, FX-001/002, ANIM-001, AUDIO-001, AI-001, CORE-004 (LADSPA + OpenCV; movit deferred): REVIEW.

## Known critical issues
- Shotcut master cannot be built on Ubuntu 24.04 (Qt 6.4); Linux dev builds need Qt ≥ 6.8.
- AI API key: moved to Windows Credential Manager on 2026-12-08 (AI-001); legacy QSettings key migrated.
- Windows build has no movit GPU effects (Alpha is CPU effects; NVENC export unaffected) — CORE-004 decision. NVENC itself is untested (no GPU in CI).

## Blockers
See `BLOCKERS.md`.

## Next priorities
1. Green Windows CI; owner runs the portable build on the reference PC.
2. UI-001 home screen with project presets; RENDER-001 export defaults.
3. TEST-003 real-video acceptance run; fix critical issues.
