# Status: CODEX

2026-12-15 · EDIT-001 is in review on fix/first-edit-workflow. See HANDOFF 8o for
local checks and the desktop test matrix. Latest public version remains 0.1.330.

2026-12-15 · The video releases through 0.1.321 passed CI. Earlier Windows build items below are historical. The new Hub and Pattimage preview has six local tests. See HANDOFF 8l.

- Role: see `CODEX_EFFECTS.md`
- FX-010 on `codex/properties-keyframes` adds inline clip time, transform
  keyframe controls and opacity rendering fixes. See HANDOFF 8i for checks.
- FX-009 on `codex/scoreboard` adds a one-clip scoreboard. See HANDOFF 8h.
  Native rendering, isolated editor controls, C++ syntax checks and MLT timeline
  tests passed. A complete Windows editor build and live timeline check remain.
- TIMELINE-005 stores track heights, track kinds and Pixel Art. The isolated
  Qt and MLT checks in `tests/engine/check_track_height.py` passed. The C++
  model still needs a Windows build and live editor interaction check.
- FX-008 checks panel compatibility and writes masks atomically. The standalone
  C++ test passed for five layouts in portrait and landscape. Full interaction
  with linked tracks and recovery of missing files still needs editor testing.
- FX-006 merged in PR #12. FX-007 is a separate local change on
  `codex/highlight-mask-performance`. Both highlight presets passed
  byte-for-byte RGB comparisons at 480p and 1080p before and after saving.
- Windows MLT 7.42 motion tests passed 15/15. Qt 6.12.1 compiled four QML files.
- Isolated checks with PySide6-Essentials passed for motion keys and scrub release.
- See `docs/development/PERFORMANCE.md` for measurements and reproduction commands.
- Next check the C++ browser changes in a Windows build, including Favorites,
  high DPI, alternating between grid and list, and hiding the dock during playback.
