# Test Plan

## Levels
1. **Unit (Qt Test)** — upstream `app/tests` (8 tests) via `ctest`; new logic gets new tests here.
2. **Engine** — `tests/engine/*.py`: render real compositions with `melt`, verify with ffprobe and pixel checks.
3. **CI smoke** — Windows: package, run engine test with bundled `melt.exe`, launch `pattistudio.exe` headless 20 s.
4. **Manual acceptance** — `ACCEPTANCE_CRITERIA.md` on the owner's PC with real footage.
5. **Performance** — `PERFORMANCE_BASELINE.md` measurements on the reference PC only.

## Coverage matrix (planned → automated where possible)
| Area | Case | Level | Status |
|---|---|---|---|
| Core | frame-exact trim, clip duration, timeline positions | Engine | automated (570-frame check) |
| Core | undo/redo stability, save/load round-trip | Unit (new) | planned (TEST-010) |
| Core | non-destructive (source checksums) | Engine | automated |
| Core | track composition, effect scope | Engine | partial (PNG overlay) |
| Media | MP4, mixed resolution/fps | Engine | automated (720p30 into 1080p60) |
| Media | VFR, audio-only, transparent images, long media, missing media, Unicode/long paths | Engine/manual | planned |
| Render | duration, fps, resolution, A/V delta | Engine | automated |
| Render | effect output, text placement | Engine | partial |
| Render | cancellation, no source overwrite on export | Manual/engine | planned |
| Reliability | reopen, missing-media relink, invalid/unsupported files, autosave recovery, low disk | Manual | planned |
| Performance | see PERFORMANCE_BASELINE | Manual | planned (needs owner PC) |

Results go to `docs/testing/results/YYYY-MM-DD_<name>.md` with commands, versions and outputs.
