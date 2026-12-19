# Open-Source Foundation Research

Date: 2026-12-08. Researcher: Lead (single Claude session).
**V** = verified (source inspected, built, or run here) · **D** = from official docs/release notes · **A** = assumption / unverified.

## Method
1. Cloned current sources: Shotcut, MLT, Kdenlive (GitHub mirror).
2. Built MLT from source on Ubuntu 24.04 (`cmake -G Ninja`, 32 s on 4 cores) and ran
   render experiments with `melt` (results: `docs/testing/results/2026-12-08_engine_baseline.md`).
3. Tried to build Shotcut master on Ubuntu 24.04: **failed** at `videowidget.h`
   (`QAbstractVideoBuffer` needs Qt ≥ 6.8; Ubuntu has Qt 6.4.2; Qt online installer
   host blocked in this environment). Windows build moved to GitHub Actions (MSYS2).
4. Checked Windows packaging availability in MSYS2 (packages.msys2.org).
5. Searched release notes for recent features.

## Shotcut
- Repo: https://github.com/mltframework/shotcut · Docs: https://shotcut.org/
- License: GPL-3.0-or-later (V, `app/COPYING`, MSYS2 PKGBUILD).
- Revision: `5364ad6b3cd083024ea21b6faa477feeeda2875d` (2026-12-05) (V). Latest release 26.11 (D, Nov 2026).
- Maintenance: very active; releases roughly monthly in 2026 (D: 26.1, 26.2, 26.4, 26.6, 26.7, 26.9, 26.11).
- Stack: C++17, Qt 6 (Widgets + QML), MLT ≥ 7.36 via pkg-config, FFTW, FFmpeg (V, `CMakeLists.txt`).
- Size: ~193k lines in `src/` (V).
- Existing capabilities (V = present in source):
  multitrack timeline (`MultitrackModel`), ripple modes incl. all-tracks and markers, split/lift/ripple delete/overwrite/replace,
  undo stack (`QUndoCommand`), keyframes dock, 155 filter UIs (`src/qml/filters/`) including
  shake, glitch, glow, RGB split, blur variants, vignette, grain, mosaic, mirror, chroma key + spill, blend mode,
  masks, text (simple/rich/typewriter), timer, motion tracker (OpenCV), time remap (speed curves), audio filters
  (gain, pan, normalize, limiter, compressor, reverb, delay, pitch, EQ, low/high pass), adjustment clips
  (needs MLT ≥ 7.41), nested project clips, proxies, preview scaling, markers, subtitles + speech-to-text
  (whisper.cpp), autosave, recent files, configurable keyboard shortcuts, export presets incl. NVENC/QSV/AMF
  encoders, hardware decoding (D: 26.1), Lottie via Glaxnimate (D: 26.6), automatic ducking (D: 26.9),
  AI “Coproducer” chat with OpenAI-compatible provider and an MCP server (V: `src/coproducer`, `src/mcp`).
- Missing (V: not found in source): dedicated Slip/Slide/Rolling **tool modes**, beat detection,
  scene/silence/black-frame detection, particle effects, effect hover preview, Premiere-style layout,
  secure credential storage (API key in QSettings — V `settings.cpp:2160`).
- Windows: official builds via MSYS2 script `scripts/build-shotcut-msys2.sh` (V); MSYS2 package
  `mingw-w64-shotcut` 26.11.15 (D).
- Tests: 8 Qt unit tests in `tests/` (V) — little timeline coverage.
- Limitations: QML + Widgets mix; heavy upstream churn (merge cost); some filters depend on frei0r/LADSPA/movit plugins
  that must be packaged separately on Windows.
- Recommendation: **selected** (see ADR-0001).

## Kdenlive
- Repo: https://invent.kde.org/multimedia/kdenlive (mirror https://github.com/KDE/kdenlive) · Docs: https://docs.kdenlive.org/
- License: GPL-3.0-only OR KDE-accepted GPL (V, SPDX headers).
- Revision: `6452399ca10e2b801d45f93a2faf049e519ddd45` (2026-12-08) (V). Release 26.04 (D); MSYS2 26.08.3 (D).
- Stack: Qt ≥ 6.10, KDE Frameworks 6, MLT (V, `CMakeLists.txt` QT_MIN_VERSION 6.10.0).
- Size: ~236k lines in `src/` (V).
- Capabilities (V in source): tool enum with Select, Razor, Spacer, **Ripple, Roll, Slip, Slide**, Multicam
  (`definitions.h:246`); sequences and nesting (tests `nestingtest.cpp`, `sequencetest.cpp`); speech-to-text
  (Whisper/VOSK via Python), SAM2 object segmentation (D: 26.04); OpenTimelineIO; 53 test files (Catch2).
- Windows: KDE Craft or MSYS2 (`packaging/kdenlive-msys2.sh`); MSVC port of MLT in progress (D, “State of Kdenlive 2026”).
- Limitations: KF6 dependency tree (dozens of frameworks), KXmlGui/KDE styling makes a custom premium UI harder,
  Python environment for AI features (conflicts with “no manual model management”), heavier build.
- Recommendation: strongest feature fit for pro tools, weaker fit for build simplicity and UI re-design. Kept as
  **reference implementation** for Slip/Slide/Roll tools and nesting (GPL-compatible; code may be studied/adapted).

## MLT Framework
- Repo: https://github.com/mltframework/mlt · Docs: https://www.mltframework.org/docs/
- License: LGPL-2.1-or-later core; some modules GPL-2/GPL-3 (V, `COPYING`, CMake options `GPL`, `GPL3`).
- Revision: `9b33b62a65fb93e941d64bb44c150096f415ddbc` (2026-12-05, reports 7.43.0) (V). MSYS2: 7.42.0 (D).
- Capabilities (V by running `melt`): multitrack tractor, transitions (affine, luma, mix, composite, qtblend),
  keyframed properties, frame-accurate in/out, FFmpeg I/O, Qt text, conforming 720p30 into 1080p60.
- Windows: MSYS2 package (D); MSVC/vcpkg support appearing (V: `vcpkg.json`).
- Recommendation: engine for both Shotcut and Kdenlive; **selected** as engine.

## FFmpeg
- https://ffmpeg.org · LGPL-2.1+/GPL depending on configuration. Used through MLT `avformat`.
  Provides H.264/H.265/AV1 (libx264/x265/SVT-AV1/aom where built), NVENC/QSV/AMF hardware encoders, D3D11VA/DXVA2/CUDA decoding.
  Exact codec set of the MSYS2 build: **A** until the CI inventory runs.

## OpenShot / libopenshot
- https://github.com/OpenShot/openshot-qt, https://github.com/OpenShot/libopenshot · GPL-3 (app), LGPL-3 (lib) (D).
- 3.5.1 (D, Apr 2026); 4.0 reported moving UI to Qt 6 (D, Phoronix headline only — A).
- Python/PyQt UI over C++ library. Historically weaker timeline performance and precision than MLT editors (A).
- Recommendation: rejected — Python UI layer and fewer pro editing tools vs Shotcut/Kdenlive.

## Olive
- https://github.com/olive-editor/olive · GPL-3. Node-based; 0.2 remained alpha for years (D, Wikipedia). Activity in 2026 unverified (A).
- Recommendation: rejected — not production-ready.

## UI technology alternatives (Electron, Tauri, Flutter, native WinUI)
Not pursued: any of them would require writing the timeline, playback and render integration from scratch
(Strategy B/C) and could not meet the one-week Alpha. Qt is already the UI layer of both MLT editors.

## Strategy comparison

| | A: Fork existing app | B: New app on MLT | C: Hybrid |
|---|---|---|---|
| Time to usable Alpha | days (Shotcut is already usable) | months | months |
| Pro features available | most (Shotcut) / more (Kdenlive) | none until built | partial |
| UI freedom | constrained by fork, but QML/Widgets are editable | full | full |
| Risk | upstream merge cost | scope explosion | integration complexity |
| Verdict | **chosen (Shotcut)** | rejected for now | rejected for now |
