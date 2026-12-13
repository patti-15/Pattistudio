# Status: CODEX

- Role: see `CODEX_EFFECTS.md`
- TIMELINE-003 stores individual track sizes on the playlist. The isolated
  Qt and MLT checks in `tests/engine/check_track_height.py` passed. The C++
  model still needs a Windows build and live editor interaction check.
- FX-006 submitted in PR #12. FX-007 is a separate local change on
  `codex/highlight-mask-performance`. Both highlight presets passed
  byte-for-byte RGB comparisons at 480p and 1080p before and after saving.
- Windows MLT 7.42 motion tests passed 15/15. Qt 6.12.1 compiled four QML files.
- Isolated checks with PySide6-Essentials passed for motion keys and scrub release.
- See `docs/development/PERFORMANCE.md` for measurements and reproduction commands.
- Next check the C++ browser changes in a Windows build, including Favorites,
  high DPI, alternating between grid and list, and hiding the dock during playback.
