# HANDOFF — Patti'studio (read this first)

**Current checkpoint, 2026-12-18.** Read 8ao through 8ar first. Local development now
starts from installed version 0.1.449 at 5a79f8a. Earlier local DESK-005
through DESK-023 remain on fix/shared-canvas-limits at 387c356. No merge,
installation or release was performed.

Written 2026-12-11 by the Claude session that held all roles (Lead, UI, Effects)
from 2026-12-08 to 2026-12-11; sections 8b-8e were added through 2026-12-13. It is for the next AI agent or developer.
Read this file, then `AGENTS.md`, then `docs/development/PROJECT_STATUS.md`.
Where this file and older docs disagree, this file is newer.

## 1. What the product is

- Patti'studio is a **Windows video editor for gaming content** (montages, edits,
  shorts). It is a fork of **Shotcut** (Qt 6 / QML / MLT), GPL-3.0.
- Owner: **Kerem**. Talk to him in **Turkish**. Code, UI text, docs and commit
  messages are in **English**.
- Kerem's reference PC: Windows 11, RTX 5060, 32 GB RAM. He tests the portable
  build or Setup.exe from GitHub Releases and sends feedback with screenshots.
- Target feel: Premiere Pro / CapCut-like layout and fluidity. Use them as **layout
  inspiration only**; never copy Adobe or CapCut assets, logos or icons.

## 2. Non-negotiable rules

1. Never claim a test, build or benchmark that was not run. Say what was verified
   and how (CI step name, screenshot, log line).
2. Non-destructive editing; never modify source media.
3. GPL compliance; keep the `// Patti'studio:` comment on project-specific blocks
   inside `app/` so upstream merges stay cheap.
4. Credentials only in the OS credential store or GitHub secrets. Never in source,
   logs, screenshots or handoffs.
5. Do not send the user's private media to AI providers without his approval.
6. No telemetry, accounts, payments, cloud sync, marketplaces or generative-AI media
   (`docs/design/OUT_OF_SCOPE.md`). No game logos or game assets.
7. **Publishing a release needs Kerem's explicit approval every time.** He usually
   says "yayınla" / "güncellemeyi yayınla" once the batch he asked for is done.
8. Kerem's priority right now: **performance and fluidity over new features.**
   His words: the app must feel smooth like Premiere.
9. Kerem asked the agent to keep working without stopping until he says stop
   ("ben dur diyene kadar durma"). Post short Turkish progress updates with
   screenshots.

## 3. Repository and branches

- Repo: `patti-15/Pattistudio` (private). Public download mirror:
  `patti-15/pattistudio-releases` (filled by CI if the `RELEASES_TOKEN` secret exists).
- The integration branch is **`claude/project-thread-b1qin0`** (open as **PR #1**
  into `main`, not merged; `main` is far behind). Feature work goes on its own
  branch and is merged into the integration branch by PR (#2-#18 so far).
  Releases are built from the integration branch.
- Upstream Shotcut lives in `app/` (subtree, base `5364ad6b`, 2026-12-05).
- Layout:
  - `app/` — Shotcut source with Patti'studio changes (C++ in `app/src`, QML in `app/src/qml`).
  - `scripts/elements/` — Python generators for presets (see section 6).
  - `tests/engine/` — melt/ffmpeg based engine tests (run in CI on Windows).
  - `docs/` — design, architecture, development, release notes.
  - `.github/workflows/windows-build.yml` — the only CI; builds, tests, packages, releases.

## 4. Build, test, release

### CI (the source of truth)
- Every push to the PR branch runs `windows-build.yml` on `windows-latest` with MSYS2:
  build (ccache, ~3 min warm), upstream unit tests, MLT inventory, many engine tests,
  a launch smoke test and a long **UI screenshot** step that drives the real app.
- UI screenshots are printed into the job log as base64 between
  `SCREENSHOTNN-BEGIN` / `SCREENSHOTNN-END`. Fetch the log with
  `gh api repos/patti-15/Pattistudio/actions/jobs/<job_id>/logs`, strip the
  timestamp prefix from each line, join and base64-decode.
- The UI step sends keys/clicks with Win32 calls; keys only reach the app if
  `pattistudio` is the foreground window. Click coordinates are tied to the CI
  window layout (1024x768); if a panel layout changes, coordinates must be updated.
- CI Python has **no PIL**; keep tests PIL-free (use rawvideo via ffmpeg pipes).
- The runner has no GPU: NVENC/QSV/AMF are never really tested in CI
  (`test_export_presets.py` skips `_qsv`/`_amf` without `--gpu`).

### Local (Linux container)
- Full local build is not possible on Ubuntu 24.04 (Qt 6.4; Shotcut needs ≥ 6.8).
  Use syntax checks: `g++ <flags> -fsyntax-only src/<file>.cpp` and
  `qmllint` for QML. `encodedock.cpp` has a known local-only Qt-version error
  (QDomDocument::setContent); ignore it.
- Engine tests run locally with melt 7.22 + ffmpeg. Local melt lacks
  `frei0r.camerashake`, so the Camera Shake check fails locally only.

### Releasing (only with Kerem's approval)
1. Make sure the PR CI run for the head commit is green.
2. Dispatch: `gh api -X POST repos/patti-15/Pattistudio/actions/workflows/windows-build.yml/dispatches -f ref=claude/project-thread-b1qin0`
3. The run publishes `v0.1.<run_number>` with notes from `docs/release-notes/next.md`,
   portable zip + Setup.exe (Inno Setup). The app's update checker
   (`app/src/updatechecker.cpp`) finds it.
4. After success: add the entry to `CHANGELOG`, reset `docs/release-notes/next.md` to
   `## What's new` / `## Fixes`, push.
- Published so far: v0.1.170, 176, 190, 220, 229, 237, 242, 248, 264, 267, 273, 280,
  285, 297, 302, 307, 313, 317, 321, 326, 330, 335, **339 (2026-12-15, latest)**.
  The GitHub Releases page is the source of truth; see the 8x sections for evidence.
- See `docs/development/RELEASE_GUIDE.md` for installer/update details.

## 5. What has been built (high level)

- **Premiere-like UI**: Home, Editing/Color/Effects/Audio/Graphics workspaces,
  collapsible side panels, Effect Controls, Source/Program tabs, tools
  (Selection, Razor, Track Select, Hand, Zoom), Alt+wheel = height of the track under the mouse.
- **Effects browser** (`app/src/docks/effectsbrowserdock.cpp`): sections Essentials,
  Trending, Transitions, Looks, Sound FX, Particles, Game, All effects. Hover preview,
  **click = trial** on the selected clip (removed unless "Keep"), double-click or drag = add.
  Trials absorb follow-up undo steps for 2 s so trying effects never stacks.
  Time effects (Hit Stop, Speed Ramp, Freeze & Replay) are tried from playhead − 1 s.
  Overlays/particles are tried on a free track above (`TimelineDock::addOverlayAt`).
- **Transitions on cuts** (`TimelineDock::cutEffects()` / `applyTransitionStyle`):
  dissolve, zoom, whip, impact cut, chromatic zoom, pixelate, strobe and more.
  Drag a transition card onto a cut (mime `application/x-pattistudio-transition`).
  Speed row Fast/Normal/Slow → setting `timeline/cutTransitionLength`.
- **Gaming tools**: Hit Stop, Speed Ramp, Freeze & Replay (QML in
  `app/src/qml/filters/pattistudio_time/`, `TimeUi.qml`, MLT `timeremap`),
  zoom/beat effects (`pattistudio_motion`, `pattistudio_zoomfocus`),
  **Mark Beats** / **Split at Markers** in timeline menus. Beat detection uses the
  music clip under the selection (`TimelineDock::musicUnder`, prefers the background
  music role) instead of the full mix.
- **Presets** (filter-sets, text templates, overlays, looks, HUD, sounds) generated by
  `scripts/elements/make_*.py`; previews by `make_previews.py`.
- **Export**: presets incl. H.264 NVENC/QSV/AMF; one-time hardware encoder probe
  (`EncodeDock::probeHardwareEncoder`); parallel processing on; thread count
  `qBound(2, cores - 2, 8)`.
- **Performance**: preview resolution Low 240p / Standard 480p (default) / High 720p /
  Full at the player's bottom right; timeline and filters UI updates throttled to ~30 Hz
  during playback; **proxy editing on by default** (hardware encode with software fallback).
- **Installer + auto update** (Inno Setup, `updatechecker.cpp`).

## 6. How presets are made

- Run the generator, e.g. `python3 scripts/elements/make_gaming.py`; it writes JSON/MLT
  preset files under `app/src/qml/...` / `share/shotcut/elements/`. Then
  `make_previews.py` renders preview thumbnails/animations with melt.
- New presets must be added to the matching list in the effects browser (e.g.
  `textTemplates`, `looks`, `kEssentialTransitions`) and covered by
  `tests/engine/test_effect_presets.py` or a dedicated test, and that test added to CI.
- MLT notes: `dynamictext` fades need the `opacity` property (qtext ignores the geometry opacity; `mark_active_ranges.py` adds it); discrete keyframes use `|`;
  frei0r filters cost a small RGBA round-trip diff on Windows (~1.9 mean), so pixel
  thresholds need slack (≥ 3.0); animated WebP merges identical frames.

## 7. Known issues and lessons

- Never use `MAIN.` inside constructors (deadlock at startup).
- When inserting code by string anchor, check the anchor does not also appear in a
  doc comment (`\qmlmethod ...`) — that once caused a link failure.
- Ctrl+Alt+B and Ctrl+Alt+K are taken; Mark Beats / Split at Markers have no shortcut.
- `hwaccel d3d11 av_hwdevice_ctx_create() failed` shows on the CI runner (no GPU); harmless there.
- AI API key: done since 2026-12-08 (AI-001, commit 1401917). It lives in Windows
  Credential Manager (`app/src/credentialstore.cpp`); a legacy QSettings key is
  migrated and removed on first read. Older docs that say "plain QSettings" are stale.
- No movit GPU effects on Windows; effects are CPU.

### Review findings (2026-12-11; status updated 2026-12-15)
- FIXED in 8b: an effect trial now absorbs only filter parameter/keyframe steps,
  not every undo step within 2 s.
- FIXED 2026-12-15 (DIST-003): the startup updater no longer starts Setup while this
  window has jobs or an export, or while another program from the installation
  folder runs (second editor, melt/ffmpeg render or proxy, Hub, Pattimage).
  `MainWindow::installUpdateWhenIdle` asks "Install when finished" / "Later" and
  polls every 3 s; `UpdateChecker::busyProcesses()` lists processes whose image
  path is under the install root. Not yet clicked through on a real PC.
- `TimelineDock::onShowFrame` and `FiltersDock::onShowFrame` skip frames during
  playback (~30 Hz). The paused frame still updates, but verify the playhead lands on the
  exact frame after stop and that audio meters don't look choppy.
- Proxy is now on by default: first open of long recordings creates proxies (disk use,
  CPU/GPU load). Watch for complaints; check the proxy folder setting.
- NVENC/QSV/AMF export and hardware proxy encoding are untested in CI (no GPU).
- `main` is far behind; PR #1 holds everything. Merge only with Kerem's approval.

## 8. Kerem's open feedback / next steps (in priority order)

> Historical list from 2026-12-11. Items 1-3 were worked on in 8b-8g and later
> releases; check the newest 8x section and ask Kerem what still feels slow before
> taking these as current.

1. **Fluidity**: play/pause and scrubbing were heavy. v0.1.248 turns on proxy editing by
   default; wait for his test. If still heavy, next ideas: lower preview scale while
   scrubbing, check `Player`/`MLT` seek path (`Mlt::Controller::seek`, consumer
   `real_time`/drop frames), avoid QML repaint storms in `timeline.qml` on frame change,
   profile audio waveform and thumbnail generation during playback.
2. **Render speed**: a 3–4 min video was too slow (15+ min before fixes). Now faster with
   NVENC + parallel processing, but he wants more. Check that hardware encode is actually
   selected on his PC and that heavy filters (frei0r) aren't the bottleneck.
3. Verify with him: Hit Stop (longer default hold ≈ 0.13 s, max 30 frames) and particle
   trial in v0.1.248.
4. Lower priority: remaining phases of the plan (pro tools, more gaming presets).
   Docs still describing older state: `PROJECT_STATUS.md`, `TASKS.md` — update them as
   you go.

## 8b. Overnight round 2026-12-12 (PR #2, branch `claude/night-perf-effects`)

Owner (Turkish, 2026-12-12 04:40): keep optimizing all night; **may publish
without asking if the tests pass**. Work done (details and numbers in
`docs/development/PERFORMANCE.md`):

- Review finding fixed: an effect try absorbs only filter parameter/keyframe
  steps (`effectsbrowserdock.cpp`), not every undo step within 2 s.
- `tests/engine/bench_effects.py`: fps of every preset with melt (run under
  `xvfb-run -a` on Linux, else Qt filters fail silently).
- Zoom/shake without rotation moved from `affine` to `qtblend` (presets, motion
  effects, cut transitions). Hidden meta `pattistudioMotionKeys` is their panel.
  Older projects with affine keep working (`rectKey()` in `PresetUi.qml`).
- Cut transitions (`limitToActiveRange()` in `timelinedock.cpp`) and presets
  marked `pattistudio:active` (`scripts/elements/mark_active_ranges.py`,
  applied in `AttachedFiltersModel::add()`) cover only the frames they change.
- Bugs fixed on the way: Impact Cut / Shake cut, Impact motion effect and Shake
  Blur Hit left the clip zoomed in; Pixelate cut left 2-4 px blocks on both
  clips; Cinematic Impact's glow brightened the whole clip after the hit.
- Animated blurs in presets and cut transitions: `frei0r.IIRblur` ->
  `avfilter.gblur` with per-frame sigma keys (`iirSigma()`), 6-9x faster; IIR
  at 0.85 (Blur cut) broke into streaks.
- MLT 7.42 on Windows still rounds through RGBA in a qtblend at rest (~1.1
  mean diff); `test_active_ranges.py` allows that per qtblend filter.
- New CI tests: `test_fast_motion.py`, `test_active_ranges.py`;
  `test_cut_transitions.py` now requires untouched frames after the effect.

## 8c. Epic trailer kit 2026-12-12 (branch `claude/epic-trailer`)

Owner: more gaming effects for epic trailers, like the After Effects /
Premiere Pro montage toolkits, without hurting speed.

- `scripts/elements/make_trailer.py`: Trailer Grade, Color Isolate Red (looks),
  Blackout Drop, Rumble Build, Shockwave Hit (hits at the playhead) and the
  Trailer Title text template. Sounds Trailer Boom and Riser in
  `make_sounds.py`.
- Cut transition `trailerhit` ("Trailer Blackout") in `cutEffects()`; card
  drawing in `EffectsBrowserDock`.
- New "Epic Trailer" section in the effects browser (`kTrailer*` lists), placed
  before "All effects" so the CI clicks on the first chips stay valid.
- Speed: the looks stay in YUV (`avfilter.eq`, `avfilter.drawbox` bars instead
  of lift_gamma_gain / saturat0r / qtcrop): Trailer Grade 45 fps at 1080p on
  one core, the older looks with bars 16-28 fps. Shockwave's lenscorrection uses
  nearest pixel because bilinear is not identity at k1 = 0, and it is marked
  in `mark_active_ranges.py`.
- Round 2 (`scripts/elements/make_montage.py`): Motion Blur (avfilter.tmix
  1-2-1), Edit CC (eq + unsharp), Invert Hit (eq contrast -1 / saturation 0;
  eq saturation is clamped to 0..3, so the negative is black and white),
  Afterimage Hit (lagfun decay keyed; 0 is identity), Hype Word (text slam) and
  the `invertflash` cut. `mark_active_ranges.py` knows eq and lagfun.
- Every filter of a hit should be keyed over the same start frames: MLT
  brightness on YUV and on RGBA differ a little, so a filter at rest before
  its first key changed the look of the frames before it on Windows
  (`test_active_ranges.py` caught Blackout Drop and Rumble Build).
- qtext only shrinks text to fit its rectangle: the title slam is a large
  natural size in a rectangle that shrinks. Local melt 7.22 ignores text
  opacity keys, so the Trailer Title preview shows both lines from the start.

## 8d. Optimization round 2026-12-12 evening (branch `claude/montage-2`)

- Text cards: qtext ignores the geometry opacity (MLT 7.22-7.42), so the
  cards never faded and stayed on screen for the whole clip. The HANDOFF note
  "geometry opacity works" was wrong. `mark_active_ranges.py` now copies those
  keys to the `opacity` property and limits the card to its keys. Kill Card on
  a 10 s clip went from 53 to 142 fps. Write new text fades as `opacity` keys,
  or keep the fifth geometry value and run the marker.
- Static bars (Letterbox 2.39, Cinematic Film) use `make_looks.bars()`, two
  drawbox fills. The look keeps no Cinematic Bars panel; the animated effect
  still uses qtcrop.
- Numbers and what was tried: `docs/development/PERFORMANCE.md`.

## 8e. Editing shortcuts and the Stat Card templates, 2026-12-13

Releases this day (owner's standing permission from 2026-12-12: publish when
the tests pass): **v0.1.285** (PR #7), **v0.1.297** (PRs #8, #9), **v0.1.302**
(PR #10) and **v0.1.307** (PR #11, built after this note was written; check
GitHub Releases). Each PR went into `claude/project-thread-b1qin0`.

- Effects browser: Recent and Favorites sections (right-click = favorite, gold
  star), Repeat Last Effect (Ctrl+Alt+E), and a **Templates** section (last
  chip, so the CI clicks on the first chips stay valid).
- **Stat Card** ("How good is it?" series of the owner's Warspear channel):
  - Renderer `app/src/statcard.cpp` (QPainter, `namespace StatCard`). The card
    settings are JSON in the producer property `pattistudio:statcard`.
    `Card::kind` picks the layout: `stats` (bars per stat), `versus` (2 sides
    mirrored or 3 stacked, winner line), `verdict` (tier letter S-F, stamp,
    line), `match` (two players, counting score, winner) and `guest` (a lower
    third name strip). `Card::defaultsFor(kind)` gives each kind's start.
  - Editor `app/src/dialogs/statcarddialog.cpp` (tabs Content, Text, Sizes,
    Bars, Icons & Badges, Panel, Animation; live preview). Themes
    (`StatCard::themes()`), saved styles in QSettings `statCard/styles`,
    style files `.statcard.json`. Each kind keeps its last card in
    `statCard/last` or `statCard/last-<kind>`.
  - Clips are image sequences under AppData/statcards/<hash> drawn on a
    thread pool at up to 30 fps (`StatCardClip::render`). The entrance is
    drawn once; idle motion repeats every `kLoopSeconds` (5 s: keep every idle
    frequency a step of 0.2 Hz) and later frames are hard links (copies where
    links fail), so clips can be 180 s long. A qimage sequence wraps to frame 0
    past its last file: that was the "restarts after 5 s" bug.
  - Opening a project re-renders missing card frames (`MltXmlChecker` ->
    `StatCardClip::fixResource`).
  - **Alt+click on a track header** (either the card track or the track right
    above, also on the name) clips that layer to the card: a hidden `shape`
    filter with the panel mask goes on the layer, the layer moves under the card
    and the card stops painting its panel (`TimelineDock::toggleClipToLayerBelow`).
    Local melt 7.22 ignores alpha in qtblend, so `tests/engine/test_stat_card_clip.py`
    only passes on CI (MLT 7.42). ffmpeg's drawbox leaves alpha at 0: the test
    writes its PNGs by hand.
- **Alt + mouse wheel** sizes only the track under the mouse
  (`trackHeightFactors` in `timeline.qml`); Shift + wheel sizes all tracks.
- The font pickers are non-editable `QFontComboBox`es (an editable one looked
  like a plain text field).
- The Glow looks were not sped up: nothing faster looked the same.

### Open with the owner
- Nobody has clicked through the Stat Card dialog, Alt+click clipping or
  per-track Alt+wheel in the real app yet (only CI tests, renders and dialog
  screenshots from a harness). He reported Alt+click not working with a PNG in
  v0.1.297; v0.1.302 widened where Alt+click works, but whether that was his
  case is not confirmed.
- Per-track heights are kept by track index for the session only; adding or
  removing tracks does not shift them.
- The cloud environment now allows `www.youtube.com` (used to read the
  channel's video titles).

## 8f. Local FX-006 review

- New Blur In/Out use Gaussian ramps. Legacy IIR effects retain their service.
  Impact settles on short clips and Beat Loop finishes on the last full beat.
- Effect thumbnails and transition samples use QPixmapCache. Hidden previews
  stop decoding. Timeline pointer moves coalesce over 16 ms, with an immediate
  flush on release.
- Windows motion tests 15/15, Qt offscreen checks and NVIDIA export on an
  RTX 5060 passed. See `docs/development/PERFORMANCE.md` for timings.
- PR #12 passed Windows run 49163058127 and merged into the integration branch.
- Released v0.1.313 on 2026-12-14 from 584cf49. Windows run 49267006614
  passed. Verified the downloaded installer against the published SHA-256.

## 8g. Follow-up changes on codex/highlight-mask-performance

- FX-007 makes static alphaspot values exactly representable as floats.
  Both Highlight presets passed pixel comparisons before and after saving.
- TIMELINE-005 saves track height factors on playlists. Existing Graphics and
  Effects track kinds and Pixel Art settings use the shotcut prefix on save.
  The XML consumer drops unprefixed custom properties on playlists and tractors.
  Old keys are read if available. Missing values cannot be recovered.
- FX-008 regenerates a missing or empty panel mask when a completed render
  remains. One whole-track background requires matching panel geometry.
  Check Alt+click, undo, mixed card sizes, and a missing mask in a full build.
- Tests: tests/engine/test_highlight_masks.py, check_track_height.py and
  check_statcard_masks.cpp (link statcard.cpp with Qt Core and Gui).
  MSVC syntax checks used Qt 6.10.2, MLT 7.42 headers and local compatibility
  declarations for POSIX types. These follow-up changes still need a full build.
- Local Windows regression checks passed for 62 video presets, 15 motion
  checks, 33 active ranges, 3 mask checks and nearest-neighbor pixel art.

## 8h. Scoreboard on codex/scoreboard

- Effects → Templates → Scoreboard. Insert once above gameplay. At a kill,
  right-click the scoreboard clip and choose Left +1 at Playhead or Right +1
  at Playhead. Edit Scoreboard at Playhead opens both icon fields, score
  history, manual time entry, text effects, transition choices and layout.
  Preview +1 simulates a change without writing it to the history.
- A fresh board starts at 0-0. It remembers the previous look and icons.
  The initial pair lives in scoreA/B and later absolute pairs are stored in
  scores by source-relative microseconds. A correction lasts up to the next
  explicit score. Timeline edits add frame_in and subtract the clip start.
  The template is one XML producer in the timeline. Keep the XML service
  for this feature. xml-clip was unstable on seeks into image sequences.
- Cached PNGs live under AppData/scoreboards. Static scores occupy one
  image each. Short change sequences start on the actual event frame.
  Project reload rebuilds missing assets from card JSON. Keep the original
  class icon files available when moving a project.
- Compile tests/engine/check_scoreboard.cpp with app/src/statcard.cpp and
  app/src/scoreboard.cpp, Qt6 Core/Gui and the app/src include directory.
  Run tests/engine/check_scoreboard_mlt.py with the executable path and
  melt and ffmpeg on PATH. Local tests passed at 30 and 60 fps including
  saving, trimming, reverse seeks and holding the final score.
- Still check the full Windows editor, undo/redo on the context menu,
  reopening a saved project and output over a recording. Released in v0.1.317,
  Windows run 49349795589. Verified tag and installer SHA-256.

## 8i. Clip Properties keyframes on codex/properties-keyframes

- Toggle the stopwatch to start animation at the playhead. Enter Clip time
  or seek, then edit a value. The diamond adds or removes the current key.
  Its context menu moves the key between its neighbors or changes the
  outgoing interpolation. Arrows seek to the previous or next key.
- Position, Scale and Opacity share the native affine transition.rect track.
  Rotation uses transition.fix_rotate_x. Disabling the stopwatch asks before
  collapsing a track to the sampled value. Simple Animate In/Out presets
  and GPU mode stay in Effect Controls. No new project format.
- MLT affine defaults to copying source alpha. Set transition.b_alpha to 0
  on new filters or explicit opacity edits. An output test caught fully
  opaque pixels at 50% without this setting.
- Run python tests/engine/check_transform_keys.py with melt and ffmpeg on
  PATH. Passed at 30/60 fps with a trimmed source, nonzero filter start,
  XML round trip, reverse seek and final hold. Local MSVC syntax checks
  passed. A local Qt harness with MLT and stand-in timeline/controller
  verified key insertion, navigation, move, hold, freeze, percentage presets
  and alpha retention. Still check live dock sync, playback and undo/redo
  interactively in the complete Windows editor.

## 8j. Release evidence and remaining checks

- PR #13 delivered Scoreboard in v0.1.317. PR #14 added Properties animation.
  The combined release is [v0.1.321](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.321)
  at abb85e4c6b968d3d29e2f7461927479c93bdf883. Use this tag for rollback
  comparisons. Work from claude/project-thread-b1qin0. Keep main separate.
- [Run 49359530419](https://github.com/patti-15/Pattistudio/actions/runs/49359530419)
  passed 9 unit tests, 15 motion presets, export stress, launch, install,
  update over a previous installation and rendering an unchanged old project.
  The informational audit recorded 85 OK, 33 no-change, 10 missing, 0 errors.
  Investigate missing services separately. The installer is 153930970 bytes,
  downloaded SHA-256 a0d1b0cdfa1bf290f1613e0d6afff673e23c4d200a6e3cada6a7b59507caf280.
  No local installation was performed.
- Manual checks still open: score a real recording at 01:00, scrub back
  to 00:59, undo, redo, save and reopen. Compare Transform and Keyframes
  on a trimmed clip and check rendered transparency. Preserve source media.

## 8k. Next assignment — Patti Creative Ecosystem V1

The owner requested this handoff first. The plan below is prospective.
Use a separate branch. New products require their own release decision.

1. **Phase 0, lead.** Audit startup, settings, home, project discovery,
   packaging and tests. Compare Krita, GIMP, GEGL, libvips, OpenCV, Qt and
   alternatives. Prototype alpha selection, layer styles and save/reopen.
   Record architecture decisions, licenses, measured results and task owners.
2. **Hub, lead and UI.** Prefer a separate Windows launcher with Applications,
   red Patti’studio and green Pattimage, independent searchable recent lists,
   presets, real status and clear errors. Launch local processes independently.
   Preserve standalone use and the video project format. No engine changes.
3. **Pattimage core.** Implement canvas, image layers, order, transforms,
   selection, undo/redo, atomic versioned portable saves and PNG/JPEG export.
   First milestone is a working Hub opening both editors.
4. **Thumbnail workflow, effects and UI.** Ctrl-click alpha, expand, contract,
   feather, duplicate and delete the interior. Add editable text, stroke,
   inner/outer glow and shadow, then masks, adjustments, quick styles,
   pixel-perfect resize, replacement, preview and quick export.
5. **Second milestone.** Exercise the 1280×720 gaming thumbnail workflow
   with background, character, item and editable styled title. Reopen and
   compare preview, PNG and JPEG. Check holes, semi-transparent edges,
   transforms, off-canvas layers, undo and zero fill opacity.
6. **Integration and release.** Exchange still frames and exported images,
   share only appropriate settings. Test process isolation, video regressions,
   memory, performance, recovery and packaging before distribution.
   No additional creative apps, account system, cloud requirement or Hub updater.

## 8l. ECO-001 / HUB-001 / IMG-001 / STYLE-001 · local preview

- Branch feature/eco-hub-pattimage started at 46583c6 after the video release
  notes and owner-requested plan. No changes to app/ or the video workflow.
  [Build instructions](docs/ecosystem/MASTER_ECOSYSTEM.md) and decisions
  ADR-ECOSYSTEM-001, ADR-HUB-001 and ADR-PATTIMAGE-001 record the split.
- Local preview folder beside this checkout is Preview-2026-12-15. Run
  PattiCreative/PattiHub.exe or PattiCreative/Pattimage.exe and retain
  _internal. Arena.pattimage is a generated, editable ten-layer local fixture.
  Do not distribute these binaries. No installer or Studio update for them.
- Six tests passed in tests/ecosystem/test_editor.py with real Qt controls,
  including Ctrl-click, Contract 5 px, deletion, effects, masks, history,
  recovery, reopen, exact PNG equality and JPEG/WebP decoding. The two
  packaged --self-test processes returned 0. Ruff check passed. See
  docs/testing/PATTIMAGE_PERFORMANCE_BASELINE.md for local CPU measurements.
- Windows check_processes.py passed against the installed Studio binary and
  packaged Pattimage. The source Hub launched temporary projects with isolated
  settings. Both processes survived 20 seconds. Studio survived Hub and image
  editor shutdown. The video fixture was unchanged. In this test only, set
  SHOTCUT_WATCHDOG=1 so the fixture owns the editor process directly. Earlier
  attempts exposed a detached launch crash and leftover watchdog children.
  Use argument-list subprocess launches and isolate the frozen DLL directory.
- Next Lead check the complete visible video regression list, archive limits,
  packaging notices and shared full-resolution frame exchange. UI should
  verify display scaling, keyboard focus, real thumbnail production, layer
  grouping and template management. Effects should test semi-transparent
  edges, mask painting and style blending on actual owner-approved sprites.
  The public channel did not yield reliably attributable art for inspection.
  Keep tests synthetic until representative art is available. Groups, custom
  keybindings and direct frame transfer are open. No public release yet.

## 8m. DIST-002 · combined Windows update

Published [v0.1.326](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.326)
from 3e951f97abecc2bbe21db5e8c7bae5478d7520d2 after renewed owner approval.
Run 325 was cancelled before publication at the owner's request during a render.
[Run 326](https://github.com/patti-15/Pattistudio/actions/runs/49413646322)
passed. Verified installer size 212809021 bytes and SHA-256
4b9cb939f4b2623a2234be2db2a8868545185b55a8d0986f5787921683745c99.
No local install. Wait until all renders finish before accepting installation.
The startup updater still launches setup before the close-event job checks.

The owner authorized this update on 2026-12-15 subject to passing checks.
The two additional desktop applications are previews. The video application
keeps its existing executable, shortcuts and project handling. Run the release
workflow only after the Windows PR run succeeds. Record tag and verification
after publication. The earlier local-only notes in 8l describe the first
prototype. Keep subsequent release approvals separate.

Build with apps/package_preview.py in an isolated Python 3.12 environment.
It runs the six editor tests, freezes both programs, collects notices, inventories
the bundle and runs both packaged self-tests. The workflow also checks process
isolation, installer upgrades, Start menu links and installed self-tests.
Continue manual thumbnail and visible video regression testing. No production
parity or full artwork acceptance is claimed.

## 8n. UI-REF-001 · released redesign, 2026-12-15

The owner supplied references and approved the Hub and Pattimage logo files.
The feature/creative-reference-ui branch keeps Studio unchanged. Local executables
are in Reference-Preview/Desktop/PattiCreative beside the checkout. Keep _internal.
The Hub banner uses painted gradients and the two app badges. Recent projects have
list and tile views. The editor now has an icon rail, rulers, grid, foreground
picker, channel selection and resizable panels. One document per window remains.
No vector path editor or pattern library was added.

Eight editor/Hub tests, Ruff, both packaged self-tests and the isolated launch
test passed. Verified seven icon resources per Windows executable and the packaged
logo bytes. Reviewed hidden Qt window grabs including 1100×690. Still check actual
taskbar pinning and mixed DPI. PR #16 merged after run 49426168604 passed.
Published v0.1.330 from 72a7181da7744f47b4994615902a1538eb42c08a in
[run 330](https://github.com/patti-15/Pattistudio/actions/runs/49432007046).
Verified the downloaded 215467398-byte setup against the published SHA-256
87a4941da0dcc9491427cc0dc82400beeb53e5a3302207e07b5de55283040fc4.

## 8o. EDIT-001 · first edit feedback, 2026-12-15

The first local checkpoint on fix/first-edit-workflow is recorded here.
For subsequent authorization, Windows tests and release see 8p.

- Drop targeting uses the release location even without a move event. Test Media,
  Explorer and Sound FX over split, scrolled, occupied and locked tracks. Audio-only
  media should use a free audio lane. Check both insert and overwrite modes.
- Single speed changes preserve the playhead inside a shortened cut. Multi-select
  Ctrl+R uses one undo macro, absolute speed and per-track ripple. This can shift
  sync between tracks. Stills, locked tracks, reverse, virtual clips and cuts touching
  transitions are skipped. Test the reported proxy split at 3x, 5x and 6x on a copy.
  Check Transform scale and source frame after save, reopen and undo. The original
  intermittent black preview is still unconfirmed in the desktop editor.
- Volume uses audioGain level keys on the existing filter. Check adding, navigating
  and removing keys after trims and during playback. Basic 3D uses one pose for
  swivel, tilt, distance and eight corner values. Enable Keep alpha for old filters.
- New Scoreboards start flush right and bottom. Seek inside one overlay and use
  L +1, Edit or R +1. Existing inset settings on saved cards are preserved.
- Test Animation In, Out and Loop and the filter icon menu. New filter-based
  transitions share an ID across both sides. Test speed, Delete, undo, save and
  reopen. Existing transitions have no retroactive pairing. Dissolves and wipes
  still use native transition clips. Green Screen links to Chroma Key Simple.
- Nest Selected Clips saves a new external MLT sequence. Keep it beside the media.
  Adjacent clips on one track only, no transitions. Ctrl+G still toggles grouping.
  Verify the child file, parent undo and relink before considering multi-track nests.

Local checks passed with Qt 6.10 and the bundled engine. MSVC /Zs on six changed
translation units, qmlcachegen on eight QML/JS files, extracted audio XML classifier,
node tests/engine/test_timeline_drop.cjs, tests/engine/test_first_edit.py (48 non-black
frames across synthetic 3x/5x cuts inside xml-clip and a 0/-20/0 dB envelope),
test_basic3d.py including RGBA pose interpolation, test_chroma_key.py,
test_cut_transitions.py, test_time_remap.py and check_scoreboard_mlt.py with a
rebuilt checker at 30/60 fps. These are isolated tests. Full Windows CI and live
editor checks above are pending. Never use the owner's original project for QA.

## 8p. EDIT-001 and EDIT-002 · released v0.1.335, 2026-12-15

Kerem requested release of both edit batches. [PR 17](https://github.com/patti-15/Pattistudio/pull/17)
passed [Windows CI](https://github.com/patti-15/Pattistudio/actions/runs/49513198850)
at 888bf3a36a5d491fe59e426f8fd439f9e5077325. The merge commit
31691e1d7892a532ae026f4bfedc41676d3973b0 was published in
[run 335](https://github.com/patti-15/Pattistudio/actions/runs/49520748024).
Installation, upgrade and old-project tests passed. Main release source is public.
The optional mirror was skipped because RELEASES_TOKEN is not configured.
Public latest returned v0.1.335. GitHub asset digest and the public .sha256 match
the build log for the 215509684-byte installer, SHA-256
b1cb43f60eda0ae22b9ef05a5bfd40e680dd4da807c0347e2021fd02d0aacd4a.

Green Screen Removal uses select0r masks combined by Minimum. Add a color
with + Color. Select grouped components in the Effect Controls row. New filter
sets get an instance ID, preserving the original native filter order and indices.
Do not infer groups from legacy stacks. The bundled engine removed green and
yellow while preserving red. An offscreen Qt test with a mock model checked
group display, child selection, toggle and Delete routing.

The icon grid now honors extended selection and viewport offsets. An isolated
Qt probe exercised six drag starts including Ctrl, Shift, across rows and after
scrolling. An offscreen DropArea probe accepted single, multi-URL and media
playlist data on the release track as copies. Verify real proxy projects,
repeated moves and mixed audio/video sync using copies only. Windows CI does
not reproduce the owner's original intermittent preview case. No local upgrade.

## 8q. ECO-002 · shared stills, local preview

The downloaded 0.1.335 installer also matched the size and digest recorded in 8p.
The owner subsequently asked to keep developing the applications. No new release.
See [image exchange](docs/ecosystem/APP_INTEGRATION.md) for the new workflow.
Use Frames-Preview/Desktop/PattiCreative beside the checkout for the local Hub
and Pattimage executables. Keep _internal. The installed Studio is unchanged.

Eleven editor and Hub tests, Ruff and both frozen self-tests passed. Reviewed
hidden Windows Qt grabs at 1100 × 690 and 780 × 530. A one-frame render test
using installed melt checked 1920 × 1080 frames 4, 5 and 14 across a red/blue cut
and PNG pixel equality. MSVC /Zs passed on frameexchange.cpp and uic processed
mainwindow.ui. A Qt probe exercised the extracted original-media guard and
ProxyManager rewrite on regular and 5x producers, malformed and missing paths.
The full Studio build, queue cancellation, actual detached launch, import into
a copy of an active timeline, undo and project reopen remain for Windows QA.
Do not substitute proxies or remove shared PNGs referenced by a project.

## 8r. DESK-003 · local recovery and preview performance

Branch fix/desktop-recovery includes feature/studio-frames. Public version remains
0.1.335. Automatic approval review blocked pushing feature/studio-frames to
patti-15/Pattistudio because the owner had not explicitly authorized this transfer.
Do not retry that transfer or send the same code through another route without
explicit approval. Continue safe local development and isolated tests. Do not
install, publish, change active projects or touch ongoing renders.

Recovery-Preview/Desktop/PattiCreative beside the checkout contains both new
desktop executables and the shared runtime. Keep them together. Fifteen tests
passed, plus the three frame boundary cases, Ruff and both frozen self-tests.
Two-window stale saves now fail before replacement and leave Save As available.
The metadata comparison cannot guarantee exclusion of simultaneous saves.
A recovered session no longer deletes its own source on open. Failed autosaves
retry, unchanged snapshots skip compression and missing snapshots regenerate.
Hub caches up to 100 validated image previews per window.

Local measurements with 40 synthetic 1280x720 projects and five refreshes per
condition gave median 73.24 ms empty vs 16.68 ms warm. A single one-layer
recovery measured 194.82 ms initially and 0.20 ms unchanged. No general speed
guarantee. Next check the original Studio proxy split issue with synthetic
media, and test recovery across a fresh process. See 8q for pending Windows QA.

## 8s. EDIT-003 · local proxy replacement regression

fix/proxy-split-length follows fix/desktop-recovery. Keep 8r's remote transfer
restriction. With a synthetic 180-frame target and a 30 fps MLT profile, an
isolated probe of Util::applyCustomProperties reproduced cumulative scaling.
After 3x, reusing the target for 5x produced 12 frames instead of 36 and the
requested 18–35 cut collapsed to 11–11. A following 6x cut had only two frames.
The fix uses the original length every time and writes the resource in MLT XML
form (speed:path). Timeline proxy replacement keeps the original export path.

The probe then passed both orders, including 3x, 5x, 6x and normal. The new
Qt test also covers negative speed and clock-form lengths. MSVC syntax checks
passed for both modified translation units. test_first_edit.py rendered 48
non-black frames and test_time_remap.py passed. These isolated tests do not
establish that all black previews have the same cause. Full Windows editor QA
still needs proxy generation after retiming, save, reopen, undo and original
resolution export on a disposable project. No installed app or user project
was changed. Next local task can verify recovery in a fresh process.

## 8t. DESK-004 · recovery across restarts

Local branch fix/recovery-restart follows fix/proxy-split-length. The 8r
restriction on remote transfers remains. No new build or release. Recovery
files now open as unsaved copies via ordinary Open, the launcher and drop.
Save As and template writes protect the Recovery folder. Saving current work
during the recovery prompt keeps the selected snapshot. Cancel preserves the
current session path. Tests use isolated local data, including the editor's
recovery directory.

All 18 desktop tests passed with offscreen Qt, including abrupt exit after
autosave, fresh-process restore and an unchanged source archive. Ruff and
git diff --check passed. Pending follow-up: improve identification of
snapshots in the recovery picker without deleting or changing older files.

## 8u. Released 0.1.339 · 2026-12-15

The owner requested checks and publication after the local work in 8q–8t.
That request authorized the transfer for this release. The earlier block in 8r
is historical. [PR 18](https://github.com/patti-15/Pattistudio/pull/18)
passed [Windows run 337](https://github.com/patti-15/Pattistudio/actions/runs/49589405119)
at d4584ef0621e18266febe2f0cebf6eba99b07014. The merge tree matched that head.
[Release run 339](https://github.com/patti-15/Pattistudio/actions/runs/49599377030)
published f0c89fae18cd8135a716b7b6d9b76bcfd588a3d5.

Both runs passed the 18 desktop tests, two frozen self-tests, 10 unit tests
including proxy_retime, engine tests, startup, isolated process checks and
installation and upgrade tests. Locally verified frame boundaries, time remap,
nested cuts and volume. Live end-to-end transfer with an edited timeline and
the owner's intermittent black preview still need a real project copy.
No local installation. The public main source serves the latest update.
The optional mirror skipped publication because RELEASES_TOKEN was absent.
Downloaded the public 215517831-byte installer without authentication. Its
SHA-256 matched the build log, release asset digest and published checksum:
501ecfff58d85a30f30c59870b134d75d97a3e5fc098126b5e3bf08264c4434f.

## 8v. Empatti brief round, 2026-12-15 evening

- Owner brief: `docs/design/EMPATTI_BRIEF.md`; status and plan:
  `docs/ecosystem/EMPATTI_PLAN.md` (EMP-001..008 done: effect stack, glow
  strength, light effects, YouTube chapters, Stat Card arrows, thumbnail
  templates, mobile preview, text max width; DIST-003 updater waits for jobs).
- **Standing approval (Kerem, 2026-12-15 23:48):** publish a release without
  asking whenever the full Windows CI run of the head commit is green; keep
  developing while tests run.
- Released v0.1.352 (EMP-001..008) and v0.1.357 (round 2). Round 2 (EMP-009..014 and
  Focus Blur): Animate in Studio (`apps/pattimage/motion.py`), Buff & Nerf
  generator (`generators.py`), Amplification counter (`amplify.py`), Bevel /
  Radial Blur / Chromatic Aberration, per-word text colors, Class Rating
  template, `Patti'studio Focus Blur` filter set.
- Released v0.1.362 (round 4, EMP-018..026). Released v0.1.359 (round 3: Light Sweep / Mask Reveal transitions, text
  perspective, linked copies). Round 4 (EMP-018..026): tournament bracket, motion
  styles + light sweep, VS screen, keyframe curve icons (`app/src/easingcurve.*`),
  amplification flash suggestions, Empatti background pack, five templates,
  Empatti Motion Pack presets, update check in Hub and Pattimage
  (`apps/updates.py`, reads `version.txt` written by the installer step), auto
  mask (`engine.cutout_mask`) and moving-character cutout (`video_cutout.py`).
- Released v0.1.377 (round 5, through b4ebad0): six + one Empatti templates,
  `apps/pattimage/animated_fx.py` (electric / fire / neon chase looping frames,
  logo stingers Slide Through / Punch In / Glitch / Neon Reveal / Corner
  Watermark, `prepare_logo` keys a dark logo background), Lightning and Flames
  layer styles (`engine.energy`), Make another format (`generators.reframe`),
  Motion Pack presets Damage Zoom / Victory Screen / Skill Spotlight / Score
  Update / Equipment Reveal, Effects panel "Empatti" chip, sound groups in
  Elements > Sounds, Stat Card themes empatti / deathknight / inferno, OpenCV
  paths with Turkish letters (`video_cutout.open_video`, `write_png`), Quick
  style (`engine.quick_style`), lightning aura on the moving cutout, template
  gallery (`TemplateGallery`, JPEG previews made with the templates), Patti Hub
  quick links (`Pattimage --tool template|logo|cutout`).
  The owner's logo lives on their PC only (Desktop\video\logo); never commit
  it: the repository is public. Pattimage remembers the chosen logo in
  `PattiCreative/brand.json`.
- Released v0.1.383 (round 6, through 2e1f42c): fire aura and Fire Burst logo style, cutout
  "Check the cut", Studio overlays Neon Border / Electric Border
  (`make_overlays.py` `_tube`, `_halo`, `_looped`; also in the Empatti chip),
  Motion Pack Before After Transition and Rating Bars. To check a Lottie
  overlay frame with alpha: `xvfb-run -a melt -profile atsc_720p_25
  "glaxnimate:<json>" out=12 -consumer avformat:/tmp/f%03d.png vcodec=png
  pix_fmt=rgba mlt_image_format=rgba` (without pix_fmt=rgba the alpha is
  dropped and soft particles look like hard discs; in= does not seek).
- Released v0.1.387 (round 7, through 3f15270). The owner wants the animations
  in Patti'studio (Pattimage keeps its own too, owner's choice 2026-12-16):
  `scripts/elements/make_logo_motion.py` (Logo Slide Through / Slam / Glitch /
  Neon Flicker / Spin Reveal / Corner Watermark filter sets, for a logo PNG on a
  track above the video), `app/src/animatedoutline.*` (traces the selected
  picture's outline, writes a looping Lottie with electric bolts or a neon
  line with trim-path comets; `addOutline` in `effectsbrowserdock.cpp`; unit
  test `app/tests/test_animated_outline.cpp`), Effects panel "Logo" chip.
  The outline lines up only while the picture fills the frame unmoved.
- Released v0.1.397 (round 8, through b973c93): owner test feedback. Opaque
  timeline background (opacity bug; `MultitrackModel::setBackgroundTransparent`
  for alpha exports); frames as clip effect vs layer (`app/src/frameeffect.*`,
  `TimelineDock::applyFrameAt`); brand logo shared with Pattimage
  (`app/src/brandlogo.*`, `%LOCALAPPDATA%/PattiCreative/brand.json`, never commit
  the owner's logo); cut transitions drawn as one see-through box on the cut
  (`CutFramesRole` / `CutOutRole`, `Clip.qml` CutHalf); Mask Reveal is a luma
  transition with a generated rounded-box PGM; Light Sweep white-out; scoreboard
  gets affine Size/Position on add; razor and ripple-trim snapping
  (`magnetPoint`, `snapGuide`); "In & Out" chip; Energy Ring rebuilt
  (`scripts/elements/make_energy_ring.py`, radial-gradient Lottie: glaxnimate
  ignores Lottie blur); title weight 7000 -> 900 (Qt 6 MLT reads 100..900).
  Untested on Windows: transition box, snapping, scoreboard handles.
- Released v0.1.403 (round 9, through d05bd34): effects redesign. Fire,
  Explosion, Sparks Burst, Fireworks are Lottie shape animations
  (`scripts/elements/make_fire.py`, `make_explosion.py`, `make_bursts.py`,
  sharing helpers in `make_energy_ring.py`); Smoke, Dust Motes, Confetti, Hit
  Marker reworked in `make_overlays.py`. `scripts/elements/add_plates.py` adds
  shadow + accent-strip plates to text presets with a background and a drop
  shadow to big titles (run by make_hud / make_empatti_motion). Update loop:
  `forEachInstalledProcess` skips this process's whole ancestor chain, names
  compare case-insensitively, the wait dialog has "Close them and install
  now" (`UpdateChecker::endOtherPrograms`). Windows behaviour untested.
- Released v0.1.494 (through 76af481, PR #27): Seeker toolkit. StatCard before/after
  (showChange, trace, signed deltas), hiddenValues poll cards, segments bar, seeker
  theme + metal edge + light pass; Dagger Slash and Shadow Fog cuts; Target Lock
  sticker; make_sounds.py (ten sounds); make_seeker.py (five text presets).
- Released v0.1.488 (through f707792, PR #26): Warm Leak cut transition, two
  pattistudio_sweep passes; the sweep filter gains tint / tint_color.
- Released v0.1.485 (through 04e006b, PRs #24, #25): pattistudio_glow (Gaussian at
  reduced size, strength 0 = untouched) replaces frei0r.glow in the presets and
  the menu Glow (frei0r meta hidden); test_glow.py. HUD: heartbeat Low HP,
  FIGHT! plate, Trailer Title subtitle; mark_active_ranges limits masks to the
  union of their inner ranges and knows vignette / lift_gamma_gain rest values.
- Released v0.1.473 (through 7030e9b, PR #23): pattistudio_sweep filter in
  libmltpattistudio replaces the masked eq Light Sweep (~3x lighter).
- Released v0.1.469 (through 1bdfb64, PR #22): Spin on qtblend with
  per-frame rects that turn round the middle (cutEffects takes the profile
  aspect), rgbsplit ordered before the qtblend zoom, Film Burn and Stretch
  cuts, Glitch zoom 12%, Lower Third / Title Center entrances, Ice stat card
  outlines and applyTheme resets the value outline. Local engine renders:
  MLT 7.36.1 built in the container (/opt/mlt736) with a cutEffects harness.
- Released v0.1.461 (through a948289): FX-011 from Codex (PR #21):
  Prism Rush / Arc Whip / Focus Bloom cuts (app/src/cinematicmotion.h),
  Glide / Snap / Recoil clip motion, Aurora and Ember scoreboard themes,
  Pattimage reopen/merge-down/manifest fixes; Save As now resolves its path
  (8.3 short temp folders on Windows hung the editor test).
- Released v0.1.457 (through 68f1a2b): Rating Bars score drives the lit
  bars and text shadow plates follow edits (app/src/presetlinks.*, PR #19);
  Repeat Last Effect on Every Marker, Y2K Pop look, Cut Out Moving Character
  slider with re-boxing on later frames and faster cut-out (PR #20).
- Released v0.1.449 (through 5a79f8a): Gaming Toolkit V1.0 (panel, Animated
  Path, Callout Builder, Head to Head, Cheap / Mid / Expensive; MLT module
  app/mltmodule with pattistudio_path / _callout / _card), Freeze Frame
  ripple trim, logo combo presets anchored at the drop position. Report:
  https://claude.ai/artifact/JoVXfKixUhNQb3oWt6yZux
- Released v0.1.442 (through e3ab5a1): tracks above V1 composite over the
  background (MultitrackModel::compositeOnBackground; V1 compositing from
  12746bd had put V2 over black), overlay borders get a unique precomp asset
  id (self-reference crash), AnimatedOutline keys a plain background, logo
  animations dropped on a video add the brand logo above it
  (TimelineDock::addLogoWithEffect), Full Screen Preview (Ctrl+F11).
  New CI test tests/engine/test_track_composite.py.
- Released v0.1.438 (through 8388052): Freeze Frame wraps a clip that is a
  plain avformat producer (from a project file or template) in a chain
  before adding timeremap; Mlt::Chain(plain producer) is invalid and gave a
  black clip. CI step "Freeze Frame test" runs tests/engine/check_freeze_frame.cpp
  beside the bundled MLT. Owner still sees black on some clip: waiting for a
  saved "freeze test" project; hwaccel d3d11 ruled out on his PC.
- Released v0.1.434 (round 15, through 56ed722): Pattimage filters Radial
  Blur, Surface Blur, Dust & Scratches, High Pass, Find Edges, Emboss,
  Vignette, Bloom (`pattimage/filters.py`, big layers worked smaller where
  it looks the same). Pattern wipes lightning, rays, bricks.
- Released v0.1.431 (round 14, through 20d9f48): Pattimage adjustments
  Curves (Ctrl+M, `adjust.curve_table` monotone cubic), Shadows/Highlights
  (quarter-size blurred luma map), Channel Mixer, Gradient Map, Auto Tone
  (Ctrl+Shift+L), Auto Color (Ctrl+Shift+B); the table-based ones run on
  8-bit LUTs in `adjust._lookup`. Select > Subject (`Editor.select_subject`,
  cutout mask on a copy of the layer). Presets Comic Book, Underwater,
  Western, Ultimate Ready (`scripts/elements/make_presets_r14.py`).
- Released v0.1.428 (round 13, through 50acb47): Pattimage History panel
  (`Document.steps()/jump()`, labels from `history_label()` which walks the
  stack to the first Editor method; `change(history=...)` overrides),
  Healing tool (J) and Edit > Content-Aware Fill (Shift+F5), both
  `adjust.heal()` (cv2 TELEA inpaint, big holes at ~40k px then upscaled).
  Studio: pattern wipes hexagon, shatter, starburst, ripple, inkblot, slash
  (`TimelineDock::patternWipe`); presets Thermal Vision, Vaporwave, Horror,
  Level Up, Headshot, Respawn (`scripts/elements/make_presets_r13.py`).
  Windows MLT 7.42 lesson: keep hit keys on whole frames (0.1 s steps) and
  key every filter from 0, or the active-range test differs on Windows.
- Released v0.1.422 (round 12, through cc2e415): Pattimage gets Gradient
  (G), Paint Bucket (Shift+G), Clone Stamp (S, Alt-click source), Retouch
  brush (O: Dodge/Burn/Sponge/Blur/Sharpen), Image > Adjustments
  (`pattimage/adjust.py`, live dialog `Editor.live_dialog`), Image/Canvas
  Size, canvas rotate/flip, Merge Down/Visible, Edit > Stroke, Color Range.
  Studio: 9 transitions (Slide Down, Flash Zoom, Pixel Glitch, and pattern
  luma wipes from `TimelineDock::patternWipe`), Fire/RGB/Pulse outline
  frames (animatedoutline.cpp), 6 presets (scripts/elements/make_presets_r12.py).
- Released v0.1.415 (round 11, through 2ef38dd): heavy overlays drawn on a
  smaller Lottie canvas as one scaled precomposition
  (`scripts/elements/shrink_canvas.py`, run after the overlay generators;
  melt 1080p: Smoke 95 -> 17 ms a frame, Light Leak 29 -> 9, Neon Border
  26 -> 9). Electric/Neon Border: bolts are one stroked path ('bolt' kind in
  make_overlays.py), the edge glow is 7 stacked strokes (1389 -> 236 layers).
  Name Tag slides in. All 85 presets render; previews checked by eye.
- Released v0.1.411 (round 10, through 365d089): `BrandLogo::keyed` keys only
  the border-connected background (colour-to-alpha for glows, dark grey
  vignettes removed) and `preparedFile` trims to content (cache name -k3).
  V1 now composites over the black background (clip opacity on V1 works).
  Preview scale change compares with `m_appliedPreviewScale`. Animated Frame
  goes before placing filters (`FrameEffect::movesPicture`), pictures get a
  full-frame Size/Position after it, and clip frames use a <=640 px Lottie
  canvas (watermark cost follows the canvas). Pattimage: live dab brush
  (`pattimage/brush.py`), Filter menu with amounts + Gaussian/Motion Blur
  (`pattimage/filters.py`), zoom at the mouse, Cut keeps the selection.
  Studio timeline clip menu "Cut Out Moving Character..."
  (`src/charactercutout.cpp`) runs `Pattimage.exe --cut-out-job`; untested on
  Windows.
- CI gotchas: the Windows runner has WiX Toolset's `melt.exe` on PATH; desktop
  render checks use `tests/ecosystem/mlt_melt.find_melt()` (MLT's melt only).
  Delete test dialogs with `shiboken6.delete()` before exit, or Python can
  crash at interpreter shutdown after the tests pass.
- Pushing cancels the running PR CI run (concurrency group per ref), and a
  second workflow_dispatch cancels a running release. Dispatch only after the
  previous release run has finished.

## 8ao. DESK-024 · Reopening a project during save confirmation

Local only on fix/reopen-saved-project. The regression test reproduced a
stale layer after saving during reopen. Pattimage now checks the file again
after confirmation. It retains the current document when the same window
saved the destination and reports competing changes before replacing edits.

24 offscreen editor tests, Ruff on both changed Python files and git diff
--check passed. Coverage includes Save, another edit and save, Discard,
external replacement and Save As to the pending destination. Metadata
checks do not lock files. Next reproduce and fix Merge Down when lower
layer opacity is zero or partial. Port earlier local work selectively
after checking compatibility with the newer editing features.

## 8ap. DESK-025 · Merge Down opacity

Local only on fix/merge-down-opacity. Ctrl+E applies lower layer opacity
to its own temporary raster before compositing. The merged layer starts at
100 percent opacity and retains the lower layer name and blend mode.

Three of four Normal opacity pairs failed before the fix. All four now
preserve RGBA bytes through merge, undo, redo and save/reload. All 25 editor
and 8 effect tests passed, plus Ruff on both changed files and git diff --check.
Backdrop-dependent blend modes with additional layers remain unverified.
Next address malformed project layer collections loading as blank documents.

## 8aq. DESK-026 · Project structure validation

Local only on fix/project-manifest-validation. Hub and Pattimage share a
lightweight manifest reader that checks version, dimensions and layer list
structure before decoding. A valid empty list remains supported. Full layer
and raster validation still belongs to the editor.

Seven malformed fixtures failed the regression test before the fix. All now
fail cleanly without replacing unsaved edits or prompting to discard them.
26 editor and 8 effect tests, Ruff on changed files and git diff --check passed.
Next review damaged compressed entries against DESK-022 on the earlier branch.

## 8ar. FX-011 · Featured motion and templates

Local branch feature/fx-cinematic-motion. Search for featured in Effects
or start from Essentials. Prism Rush, Arc Whip and Focus Bloom combine
motion, light and focus at cuts. The existing Whip Pan and Slide pairs
use directional blur. Flash Zoom softens before a lower exposure peak.
Hover previews approximate the cut using its camera path.

Glide and Snap play at either clip edge. Recoil Hit adds a damped kick.
Use Strength and Duration in Effect Controls. Exit trials seek to the tail.
Node samples the QML curves in scripts/elements/cinematic_keys.cjs for
make_previews.py. All five generated WebP clips have 48 frames at 256 × 144.
Aurora and Ember are available as scoreboard and stat card templates.
Arena scoreboards add tinted panels and a sweep on the scoring side.

MSVC syntax checks passed for both docks and the card dialog. The Qt
scoreboard test built and passed including both themes. MLT checks passed
at 30 and 60 fps. All 11 affected QML files compiled to bytecode. Curve
checks covered 24, 30 and 60 fps. Isolated renders with the extracted C++
cutEffects implementation and sampled QML curves verified both sides of
eight transitions plus five motion effects at 24 fps. Frames after the
active ranges matched the control. The existing motion checks passed 15/15
and the cut transition suite passed. Browser wiring checked in source only.

No installation or publication. Next verify search, preview, duration edits,
favorites, drag, undo and reopen in a full isolated Windows build. Preserve
the previous DESK-024 through DESK-026 fixes on this branch.

## 9. Where approvals and notes are kept

- `CHANGELOG.md` and `docs/release-notes/` — what shipped.
- `docs/agents/*_STATUS.md` and `docs/agents/handoffs/` — older per-role status.
- The previous agent also kept an approvals log outside the repo; the release approval
  rule above is what matters.

## EDIT-031 (REVIEW) — project cuts, captions and Pattimage

- Timeline clip menu or Selection > Saved Cuts moves selected/all clips into Media in one undo macro. Each cut is separate. Locked tracks and overlapping transitions block the operation. Check undo/redo, save/reopen, drag-back, proxies and filter retention in a Windows build.
- Head to Head > Saved cuts uses the video file and source in/out, not timeline effects. Gaming > Meme Captions inserts a pop per word or a pop/slide line. Trim words for speech sync.
- Pattimage removes animated/video creation entries from UI and Hub shortcuts. Internal helpers remain for compatibility. Text supports inner/outer glow and Effects opens their settings. Alt + mouse drag adjusts brush size horizontally and hardness vertically. Clone keeps Alt-left sampling.
- Local checks: MSVC /Zs on five changed units, 47 editor/effect/template/cutout tests, bundled melt tests/engine/test_saved_cuts_captions.py on synthetic XML. No installed app changes or release.

## FX-012 (REVIEW) - Effects panel and cinematic cuts

Based on released EDIT-031 v0.1.505 (Windows run 52344986331, installer digest and Hub detection checked).
- Skyfall, Eclipse and Echo Punch in Essentials and Transitions. Shared paths drive preview and timeline. Search cinematic, sinematik, gecis, zoom punch, favorites or recent.
- Focus the panel, Ctrl+F, Down and arrows to browse, F toggles favorites, Space trials, Enter applies, Esc cancels. Verify focus/shortcut conflicts, drag, favorites and undo on an interactive Windows build.
- Removed the hidden search tree copy. Only the active transition keeps up to 25 samples, reset on exit. The counter measures draw calls, not export speed.
- Local MSVC syntax checks passed for both docks. Compile tests/engine/check_effect_browser.cpp with app/src includes and Qt6 Gui/Core, run offscreen with a sample output path, then pass that path to tests/engine/render_cinematic_paths.py with --melt and --ffmpeg. 12012 poses checked, 25 draws in 360 ticks at 1x DPR. All 12 sample sides rendered, no difference at sampled frames outside the cuts. Published v0.1.506 from 4999561 in GitHub run 52418941787. First attempt failed the Damage Flash range comparison, three local checks and the unchanged Windows retry passed. Cause unconfirmed. Installer/update checks passed, Hub detects the release from 0.1.505 and the published SHA-256 matches GitHub metadata.

## TOOLS-012 (REVIEW) - Moving characters and Saved Cuts

- Timeline > Selection > Saved Cuts supports copy selected, move selected or move all. Move all resets the playhead. Open Media > Saved Cuts, search by name, path, time or type, use Ctrl/Shift for multi-select or double-click to queue repeated takes and drag to reorder. The queue takes precedence. Rebuild at the playhead on new tracks in sequence with fresh clip IDs and one undo group. Head to Head A/B uses the same chooser for one file-backed video per side and only the original trim.
- Cut Out Moving Character uses local Pattimage tracking and GrabCut. Prev/Next Box, Guided interpolation (holds last box), one-frame Preview Mask, quality, edge and feather controls. Default overlay follows a moved source, optional Saved Cuts output leaves the timeline untouched. Check the saved path if the original is gone or changed. Standalone clip export now isolates temporary frames and keeps existing outputs.
- Local checks passed with Qt 6.10.2, MSVC C++17 syntax on five production files, offscreen tests/engine/check_saved_cut_picker.cpp and check_character_box.cpp (also ran the latter with a synthetic AVI and a launcher forwarding to Pattimage.py), 57 Python tests across test_video_cutout, test_editor, test_effect_stack, test_templates and test_cutout, plus test_saved_cuts_captions.py with bundled melt.
- Pending packaged Windows QA: save/reopen a mixed project, restore reordered cuts from Source mode, undo/redo, compare Head to Head ranges, check both destinations and cancellation on real footage. Fast motion and overlapping actors can require extra boxes. Published v0.1.507 from fd34f0e via Windows run 52522416700. Installer, upgrade and Head to Head render checks passed. Hub detects the update from 0.1.506 and the checksum matches GitHub asset metadata.

## TOOLS-013 (REVIEW) - Region Mask and gaming templates

- Gaming > Masks exposes Cut Out Moving Character and Region Mask. Both are also on the clip menu. Select one unlocked video clip, mark start and inclusive end using the timeline playhead, draw a rectangle or ellipse, then scrub in the dialog. Copy creates a separate masked video on a new track. Erase applies alpha subtraction to that range. No source file writes. Static mask, one clip only. Erasing a single source frame zero or clips touching overlapping transitions is blocked.
- Gaming > How Good Is It? opens Prism. Fresh defaults show values out of ten. Existing card settings are preserved. Head to Head uses the card module for animated backing plates and result graphics. Video and finish hold allow proportional upscaling.
- Local checks: MSVC C++17 syntax on six production files. Qt offscreen tests/engine/check_region_mask.cpp with statcard.cpp, Qt Widgets/Gui/Core/Test and QT_QPA_FONTDIR set to Windows Fonts. Pass an output directory to save samples. Head to Head example uses sample typography, actual text is editable in MLT. Stat card mask checks passed for six kinds x two orientations. Ran tests/engine/test_region_mask.py with the path to bundled melt as its positional argument. Verified both shape operations with a trimmed XML playlist. Ran test_head_to_head.py with 640x360 and 1280x720 testsrc2 sources. A low-resolution fit failure was fixed without changing thresholds.
- Published in v0.1.508. Pending manual checks include copy/erase, undo/redo and project reopen with real footage.

## TOOLS-014 (REVIEW) - Selectable gaming graphics

- Head to Head > Look > Graphics has Arena Pro, Studio Clean, Cinema Gold, Creator Pop and Classic. Preview looks shows sample results before applying the palette, font, sizes, divider and graphic style. The look travels with the preset and with each MLT card. Legacy presets use Classic.
- How Good Is It? > Content > Theme includes four coordinated looks alongside Prism and the existing themes. Rating labels and values sit above the bars. The picker shows palette swatches. Winding fill keeps overlapping glyph outlines solid.
- Local MSVC C++17 syntax passed for the dialogs, timeline, template builder, gaming templates and card module. Build tests/engine/check_template_looks.cpp with app/src/statcard.cpp and app/src/duelsettings.cpp, include app/src and link Qt Gui/Core. An optional output PNG shows the four matching pairs with example text. This passed with Qt 6.10.2 offscreen and Windows fonts, including preset round trips, old preset fallback and rating data preservation. check_statcard_masks passed in landscape and portrait for all six card kinds.
- Sample artwork is not an editor export. Published v0.1.508 from 87b0903 via [Windows run 52968531099](https://github.com/patti-15/Pattistudio/actions/runs/52968531099). Head to Head fit/timer/hold, card mask, stress export, launch and upgrade tests passed. Hub detects the release from 0.1.507 and the SHA-256 file matches GitHub metadata. Manual inspection of each final style in the packaged editor is pending.
