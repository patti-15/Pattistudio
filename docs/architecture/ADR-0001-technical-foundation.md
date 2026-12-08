# ADR-0001: Technical foundation — fork Shotcut (Qt 6 + MLT)

- Status: **Accepted** (owner approved option “Shotcut çatalı (Qt6 + MLT)”, 2026-12-08)
- Deciders: Project owner (Kerem); Lead developer
- Evidence: `docs/research/OPEN_SOURCE_RESEARCH.md`, `FEATURE_COMPATIBILITY_MATRIX.md`,
  `docs/testing/results/2026-12-08_engine_baseline.md`

## Context
The owner needs a usable personal Windows editor within one week (Alpha that edits a real
YouTube video end to end), with a Premiere-like workflow, simple one-click effects, and
long-term extensibility. Building a timeline, playback engine, A/V sync and exporter from
scratch is months of work and the main reliability risk.

## Options
1. **Fork Shotcut** (Qt 6 Widgets/QML + MLT) — Strategy A.
2. Fork Kdenlive (Qt 6.10 + KDE Frameworks 6 + MLT) — Strategy A.
3. New Qt/QML application on MLT — Strategy B.
4. Hybrid (e.g. web/Electron UI + MLT/FFmpeg backend) — Strategy C.
5. OpenShot/libopenshot or Olive — rejected early (see research).

## Decision
Option 1. Shotcut source is vendored in `app/` with `git subtree --squash`
(upstream commit `5364ad6b`, 2026-12-05) so upstream fixes can be pulled later.
Windows builds use MSYS2 UCRT64 packages (Qt 6, MLT 7.42, FFmpeg, frei0r) in GitHub
Actions and are shipped as a **portable folder** (no installer for Alpha).

## Justification
- Shotcut already covers most Alpha acceptance criteria (import, multitrack, trim/split/ripple,
  transitions, text, keyframes, undo/redo, save/load, MP4 export, proxies, autosave).
- Many requested effects already exist as MLT filters with QML UIs (shake, glitch, glow, RGB split,
  chroma key, blend modes, timer, motion tracker, time remap, normalize/limiter, ducking).
- Effects are added as a folder of QML (`meta.qml` + `ui.qml`) per filter — a cheap, isolated way
  to add one-click presets and simplified controls.
- Adjustment Clips give “effects as independent timeline blocks” and adjustment layers.
- Dependencies are Qt + MLT only (no KDE Frameworks); official Windows build path via MSYS2.
- Very active upstream (monthly releases, commits days old).
- The MLT engine was verified here: frame-exact trims, 720p30→1080p60 conform, dissolve,
  keyframed PNG overlay with alpha, text, audio mix, 1080p60 H.264/AAC export, sources unchanged.

## Disadvantages / known limitations
- No Slip/Slide/Rolling tool *modes*, no true nested sequences, no beat/scene detection:
  must be implemented (Kdenlive is a GPL-compatible reference for tools and nesting).
- Mixed Qt Widgets + QML UI; a premium redesign is substantial work.
- Weak automated test coverage upstream (8 unit tests); we must add our own.
- Upstream churn: every local change in `app/` raises merge cost. Mitigation: small, marked changes;
  prefer adding new files/filters over editing core files.
- Several effects rely on optional plugins (frei0r, LADSPA, movit, OpenCV, whisper.cpp) whose
  availability in the MSYS2 build must be verified and packaged.
- API keys are stored in QSettings upstream — must move to Windows Credential Manager (AI-001).
- GPL-3.0: Patti’studio stays GPL; proprietary distribution is not possible.

## Migration risks
- Diverging too far from upstream makes `git subtree pull` painful → keep a list of patched files in
  `INTEGRATION_CONTRACTS.md`.
- If Shotcut's timeline model proves unable to host Slip/Slide/nesting cleanly, porting those parts
  from Kdenlive or switching foundation would be a major change requiring a new ADR and owner approval.
- MSYS2 rolling packages can change between CI runs → versions are logged per run; pin if a regression appears.

## Not chosen because
- Kdenlive: best pro-tool coverage but requires Qt ≥ 6.10 + KF6 + Python env for AI features;
  heavier Windows build and harder UI rework.
- New app on MLT: cannot reach a usable Alpha in a week; re-implements solved problems.
- Hybrid web UI: same as above plus IPC/preview latency risks.
