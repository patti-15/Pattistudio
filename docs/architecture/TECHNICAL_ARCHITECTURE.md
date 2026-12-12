# Technical Architecture

Reflects the selected foundation (ADR-0001). Sections marked **(upstream)** describe
Shotcut/MLT behavior verified in source; **(planned)** are Patti’studio additions.

## Application architecture (upstream)
- `app/src/main.cpp` — Qt application, command line, branding (Patti’studio patch).
- `MainWindow` — docks, actions, undo stack. Docks: Timeline, Playlist (media bin), Filters, Keyframes,
  Markers, Subtitles, Encode (export), Jobs, Recent, Files, Scopes, Notes, Coproducer (AI chat).
- `Mlt::Controller` (`mltcontroller.cpp`) — owns profile, producer, consumer, seeking.
- `MultitrackModel` — timeline model (Qt item model) over an MLT tractor.
- `src/commands/*` — `QUndoCommand`s for every timeline/filter edit.
- QML: timeline view, filter panels, keyframes panel, per-filter UIs in `src/qml/filters/<name>/`.

## Runtime / threading (upstream)
- UI thread: Qt event loop, models, QML.
- MLT consumer threads render frames for preview (`real_time` frame-dropping) and export;
  MLT slices for parallel pixel work; FFmpeg decoder threads.
- Background jobs (`JobQueue`): proxies, export (`melt` child process), waveform/thumbnail, speech-to-text.
- Export runs as a separate `melt` process reading a saved MLT XML (isolation from UI crashes).

## Media pipeline (upstream)
FFmpeg (`avformat` producer) → MLT frame (image + audio) → filters → tractor/transitions → consumer
(SDL/Qt preview or `avformat` encoder). Hardware decoding via FFmpeg hwaccel (D3D11VA on Windows, 26.1+).

## Time representation
MLT positions are integer **frames** at the project profile frame rate (rational `frame_rate_num/den`).
Clip `in`/`out` are frames of the source conformed to the profile. Keyframes are stored as
`frame=value` (or timecode) strings. Source-time mode for timers (DES-094.c) must convert through
speed/time-remap filters explicitly (planned).

## Audio (upstream)
MLT mixes tracks via `mix` transitions; 32-bit float pipeline since 26.9 (doc). Filters: volume/gain,
pan, normalize (1/2-pass), limiter, compressor (LADSPA), pitch (rubberband).

## Effects (upstream + planned)
Each effect = MLT filter service + QML `meta.qml` (metadata, keywords) + `ui.qml` (controls) +
optional `vui.qml` (on-preview handles). Patti’studio presets (planned) are additional filter folders
or filter-sets (`app/filter-sets/`) that configure existing services with 2–5 simple controls.
See `EFFECT_SYSTEM.md`.

## Rendering / GPU strategy
- Export: `avformat` consumer; codecs from FFmpeg; hardware encoders (NVENC/QSV/AMF) through presets.
- GPU effects: MLT `movit` (OpenGL) and `placebo` modules exist upstream; availability in the Windows
  build is **unverified** — CPU path is the baseline. GPU claims require measurement (PERFORMANCE_BASELINE.md).
- 2026-12-08 decision (CORE-004): the Alpha ships **without movit**. MSYS2's MLT package is built with
  `MOD_MOVIT=OFF` and MSYS2 has no movit package, so it would need a from-source build of movit and the
  MLT module; upstream labels GPU processing experimental. Selecting GPU mode without movit falls back to
  CPU (`MainWindow::onGpuNotSupported`). GPU encoding (NVENC) is separate and stays available.
- Preview scaling and proxies reduce preview cost without affecting export.

## Serialization
MLT XML (`.mlt`) with Shotcut metadata properties (`shotcut:*`). See `PROJECT_FORMAT.md`.

## Extension boundaries
- New effects/presets: add filter folders / filter-sets; avoid editing core models.
- New engine services: MLT module (C/C++) — only for real gaps (e.g. particles, radial blur).
- AI: Coproducer provider interface + MCP tool registry (`src/mcp/`). See `AI_INTEGRATION.md`.

## Error handling (upstream)
Project load runs `MltXmlChecker` (repairs, missing-file relink); autosave recovery on restart;
jobs report failures in the Jobs dock; logs in AppData (`pattistudio` folder).

## Testing strategy
- Upstream Qt unit tests (`app/tests`, `ctest`).
- Engine tests (`tests/engine/`) render real compositions with `melt` and verify with ffprobe.
- Windows CI: build, tests, packaging, launch smoke test on every push.
- Manual acceptance test: `docs/testing/ACCEPTANCE_CRITERIA.md`.
