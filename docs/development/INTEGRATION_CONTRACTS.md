# Integration Contracts

## Upstream patch list (files changed in `app/` vs Shotcut `5364ad6b`)
Keep this list current; it is the checklist for `git subtree pull`.

| File | Change | Task |
|---|---|---|
| cinematicmotion.h, TimelineDock, EffectsBrowserDock, statcard, statcarddialog and pattistudio_motion | Use existing timed filter stacks, card JSON and qtblend keys. Featured search and themed scoreboard keys use the existing template editor. | FX-011 |
| util.cpp, proxyretime.h, docks/timelinedock.cpp, tests/test_proxy_retime.cpp and tests/CMakeLists.txt | Cache replacement media length in frames before any cut changes. Store timewarp resource as speed:path. Preserve original paths on repeated proxy replacement | EDIT-003 |
| src/frameexchange.cpp, mainwindow.h and .ui, src/CMakeLists.txt | Two File menu actions. Use the existing MeltJob queue and proxy rewrite for stills. Import returned PNGs via PlaylistModel only on request | ECO-002 |
| AttachedFiltersModel, FilterController, EffectsBrowserDock, select0r, AttachedFilters.qml, playlist model, dock and icon view, timeline | Preserve shotcut:pattiGroup and shotcut:pattiTitle. Native filter row numbers remain stable under composite controls. Multiple color masks use Minimum. Media drags copy unique source rows | EDIT-002 |
| TimelineDock, ElementsDock, timelinecommands, multitrackmodel, views/timeline, AdjustSection, AvformatProducerWidget, basic_3d, bluescreen0r, statcard.h | EDIT-001 uses existing audioGain level and ganged corner parameters. Preserve shotcut:pattiCut, shotcut:pattiIncoming and shotcut:pattiStyle on timed filters. Nest uses external xml-clip. See HANDOFF 8o | EDIT-001 |
| `app/src/widgets/transformsection.{cpp,h}`, qmltypes/qmlfilter.cpp and models/keyframesmodel.cpp | Clip-relative controls for native affine keys. Preserve rectangle alpha in geometry edits and reject invalid parameter selections | FX-010 |
| `app/src/scoreboard.cpp`, statcard, statcarddialog, timeline and effects docks, mltxmlchecker, src/CMakeLists.txt | Score events in source microseconds, transparent XML overlay with image holds and score-change animations | FX-009 |
| `app/src/models/multitrackmodel.{cpp,h}`, timeline.qml, mltcontroller.cpp and shotcut_mlt_properties.h | Store track height, track kind and pixel art settings with the XML consumer's shotcut prefix | TIMELINE-005 |
| `app/src/statcard.{cpp,h}`, statcarddialog.cpp and timelinedock.{cpp,h} | Check shared mask geometry and recover missing masks | FX-008 |
| `app/src/qml/filters/mask_alphaspot/{ui,vui}.qml` | Static geometry and softness use the mask's internal float precision | FX-007 |
| `app/src/docks/effectsbrowserdock.cpp` | Bound thumbnail caching and stop hidden preview work | FX-006 |
| `app/src/qml/filters/pattistudio_motion/` | Gaussian ramps for new blurs, legacy IIR controls, short clip timing | FX-006 |
| `app/src/qml/views/timeline/timeline.qml` | Coalesce pointer seeks and flush on release | FX-006 |
| `app/src/main.cpp` | Organization/application name, display name “Patti’studio” | CORE-002 |
| `app/src/CMakeLists.txt` | Output name `pattistudio`; `SHOTCUT_NOUPGRADE` | CORE-002 |
| `app/packaging/windows/shotcut.rc.in` | Version-info strings; icon `pattistudio.ico` | CORE-002 |
| `app/icons/resources.qrc`, `app/src/mainwindow.ui`, `app/src/main.cpp` | Patti’studio logo (window icon, splash) | CORE-002 |
| `app/src/mainwindow.cpp` | “Patti'studio Presets” section at top of video mode menus; upstream list moved under “Standard” | UI-001 |
| `app/src/mainwindow.cpp` (`changeTheme`), `app/src/resources/qtquickcontrols2-dark.conf`, `app/src/qml/views/timeline/{timeline,Clip}.qml` | Red/black/gray theme and timeline colors | UI-004 |
| `app/src/docks/timelinedock.cpp` (toolbar) | Short timeline toolbar: menu, Split, Delete, Generate, Marker, (spacer) Snap, Magnetic, zoom; other actions stay in the menu with their shortcuts | UI-002 |
| `app/src/docks/timelinedock.cpp` | Premiere shortcuts (split, ripple trim, zoom, paste attributes); ripple → “Magnetic Timeline” | UI-005, TIMELINE-001 |
| `app/src/mainwindow.{h,cpp}` (`applyPattistudioEditingLayout`) | Code-built default Editing layout: library left, player center, properties/filters/export right, timeline bottom | UI-002 |
| `app/src/docks/encodedock.cpp` (`kPattistudioPresets`) | “Patti’studio” export preset category: H.264 Best (CPU), H.264 NVIDIA, H.265 NVIDIA, H.264 Draft (all MP4) | RENDER-001 |
| `app/src/credentialstore.{h,cpp}` (new), `app/src/settings.cpp`, `app/src/CMakeLists.txt` (`advapi32`), `app/tests/` | AI API key moved from QSettings to Windows Credential Manager | AI-001 |
| `app/filter-sets/Patti'studio *` (5 new files) | One-click effect presets: Camera Shake, RGB Split, Glitch, Glow, Vignette | FX-001 |
| `app/src/mainwindow.ui`, `app/src/mainwindow.cpp` (`centerLayoutInRemainingToolbarSpace`, `adjustMainToolbar`, `updateLayoutSwitcher`, `setupAndConnectDocks`) | Minimal toolbar (Open, Generate, Save, Undo, Redo, red Export on the right); no layout switcher; panels renamed Playlist→Media, Filters→Effects | UI-002 |
| `app/icons/pattistudio/` (new), `app/icons/resources.qrc`, `app/src/mainwindow.cpp` (`changeTheme`, toolbar style) | Minimal Lucide line icon theme `pattistudio` (inherits `dark`); compact icon+label toolbar; Export uses upload icon | UI-004 |
| `app/src/qml/filters/audio_limiter_av/` (new) | “Peak Limiter” audio filter on FFmpeg `alimiter` (upstream Limiter needs swh LADSPA, absent on Windows) | AUDIO-001 |
| `app/src/mainwindow.{h,cpp}` (`updateExportLock`) | Timeline, Keyframes, Effects, Properties, Media panels and Undo/Redo disabled while an export (EncodeJob) runs | RENDER-003 |
| `app/src/jobs/meltjob.h`, `app/src/jobqueue.cpp` | Jobs panel shows measured frames-per-second and frame count for export jobs | RENDER-004 |
| `app/src/settings.cpp` | Default video mode `atsc_1080p_60` | UI-001 |
| `app/src/**` (≈15 .cpp, 4 .ui, 1 .qml) | “Shotcut” → “Patti’studio” inside translatable UI strings; About dialog heading + Shotcut credit | UI-003 |
| `app/src/**` (10 files) | `qApp->applicationName()` → `QGuiApplication::applicationDisplayName()` in user-visible titles | CORE-002 |

## Contracts between roles
- **Timeline model** (Lead): `MultitrackModel` + `src/commands/` are the only way to mutate the
  timeline. UI code calls actions/commands, never MLT directly.
- **Effect contract** (Effects ↔ Lead): an effect = MLT service + `qml/filters/<id>/` folder (see
  `EFFECT_SYSTEM.md`). Effects never change the timeline model.
- **Effect controls** (Effects ↔ UI): 2–5 controls using upstream QML controls; category + keywords in `meta.qml`.
- **Project metadata**: Patti’studio properties use the `pattistudio:` prefix (`PROJECT_FORMAT.md`).
- **Track kinds**: `pattistudio:track_kind` on a video track's playlist ∈ {graphics, effects}; absent = video. Audio tracks are always audio (TIMELINE-004, implemented; model role `trackKind`).
