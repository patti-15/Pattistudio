# Task Board

Statuses: BACKLOG · READY · IN_PROGRESS · BLOCKED · REVIEW · DONE (only with verified acceptance criteria).
Agent column: L = Lead (Claude 1 role), U = UI (Claude 2 role), E = Effects (Codex role).
All roles are currently held by one Claude session.

## Sprint 1 — Alpha 0.1

| ID | Title | Agent | Pri | Depends | Status | Acceptance criteria / tests |
|---|---|---|---|---|---|---|
| DIST-004 | Centralize suite updates in Patti Hub | E | P1 | CONV-001 | REVIEW | [Local verification and remaining installer checks](../agents/CODEX_STATUS.md#dist-004) |
| CONV-001 | PattiConvertor in Patti Hub | E | P1 | — | REVIEW | [Windows and online checks](../agents/CODEX_STATUS.md#conv-001) |
| FX-011 | Featured cinematic transitions, effects, templates and paired entrances and exits | E | P1 | FX-010 | REVIEW | Render, QML and MSVC checks in HANDOFF 8ar. Full editor interaction pending |
| DESK-026 | Reject malformed project layer collections | E | P0 | DESK-025 | DONE | 26 editor and 8 effect tests passed including seven invalid manifests and a valid empty canvas |
| DESK-025 | Preserve opacity when merging down | E | P0 | DESK-024 | DONE | 25 editor and 8 effect tests passed including RGBA parity after undo, redo and reload |
| DESK-024 | Prevent stale reopen after saving during confirmation | E | P0 | DESK-004 | DONE | 24 editor tests passed including Save, Save As, Discard and competing writes |
| DESK-004 | Protect recovery archives on ordinary open and Save As | E | P0 | DESK-003 | DONE | Two-process abrupt exit and restore, Save As, confirmation and cancellation tests passed. See HANDOFF 8t |
| EDIT-003 | Preserve each split speed when reusing a replacement proxy | E | P0 | EDIT-001 | REVIEW | Reproduced invalid 5x and 6x lengths. Local Qt, MSVC and render checks passed. See HANDOFF 8s for pending live preview |
| DESK-003 | Protect recovered projects and reduce repeated preview reads and autosaves | E | P0 | ECO-002 | REVIEW | 15 tests and frozen self-tests passed. See HANDOFF 8r for measured results and remaining limitations |
| EDIT-002 | Green Screen Removal, composite controls and multi-file dragging | E | P0 | EDIT-001 | DONE | Two-color engine, group routing, media drag probes and Windows release passed. See HANDOFF 8p |
| EDIT-001 | First real edit feedback on drag, speed, audio, Basic 3D, overlays and clip controls | E | P0 | FX-010 | REVIEW | Released in 0.1.335. Windows checks passed. Confirm original proxy case on a copy per HANDOFF 8o–8p |
| UI-REF-001 | Apply owner reference layouts and logos to both desktop tools | U | P0 | DIST-002 | REVIEW | Eight tests, two frozen self-tests, icon resources and isolation passed. Check live Windows DPI and taskbar appearance |
| DIST-002 | Ship the Hub and image editor preview in the Windows update | L | P0 | HUB-001, IMG-001 | DONE | [Run 326](https://github.com/patti-15/Pattistudio/actions/runs/49413646322) passed notices, shortcuts, installed self-tests and upgrade. SHA-256 in HANDOFF 8m |
| ECO-001 | Baseline, launcher contract and architecture validation | L | P0 | FX-010 | REVIEW | HANDOFF 8j and ADR-ECOSYSTEM-001, ADR-HUB-001, ADR-PATTIMAGE-001 |
| HUB-001 | Independent application launcher and recents | U | P0 | ECO-001 | REVIEW | Theme, recents and two-process tests passed. Check visible scaling |
| IMG-001 | Portable image documents and canvas | L | P0 | ECO-001 | REVIEW | Save, reopen, recovery, undo and export passed on generated projects |
| STYLE-001 | Alpha selection and editable thumbnail styles | E | P0 | IMG-001 | REVIEW | Contract 5 px, delete, glow, text and PNG equality passed. Test real artwork |
| TEST-001 | Video regression and production thumbnail pass | L | P0 | HUB-001, STYLE-001 | READY | Complete owner workflow on Windows before release |
| ECO-002 | Cross-app transfer and shared assets | L | P1 | TEST-001 | REVIEW | Frame cuts, alpha, thumbnail, missing originals and frozen desktop tests passed. Full Windows Studio round-trip pending per HANDOFF 8q |
| FX-010 | Edit Transform keyframes in clip Properties | E | P1 | FX-009 | REVIEW | Isolated Qt controls and real 30/60 fps render checks passed. Verify undo and dock sync in the Windows editor |
| FX-009 | One-clip scoreboard with playhead scoring and class icons | E | P1 | FX-008 | REVIEW | Offscreen editor and 30/60 fps MLT seek/trim tests passed. Full editor integration pending |
| FX-008 | Repair missing stat card masks and guard shared panel shapes | E | P1 | FX-006 | REVIEW | Mask rendering, cache repair and layer clipping checks |
| TIMELINE-005 | Preserve track heights, kinds and Pixel Art when saving | U | P1 | FX-006 | REVIEW | Qt model changes and project round trip |
| FX-007 | Avoid redundant static highlight mask redraws | E | P1 | FX-006 | REVIEW | Pixel parity and repeated performance tests |
| FX-006 | Speed up Blur In/Out, browsing and scrubbing | E | P1 | FX-004 | REVIEW | Compare renders, check legacy blur and hidden previews |
| CORE-001 | Foundation research + ADR-0001 | L | P0 | — | DONE | ADR accepted by owner 2026-12-08 |
| CORE-002 | Import Shotcut into `app/`, rebrand (name, exe, settings dir, no auto-update) | L | P0 | CORE-001 | REVIEW | Windows build shows “Patti’studio” title; exe `pattistudio.exe`; settings under `Pattistudio\pattistudio`; no upgrade check. Evidence: CI + owner launch |
| CORE-003 | Windows CI build + portable package | L | P0 | CORE-002 | DONE (CI run 48065684554; owner launch pending) | CI green; artifact runs on owner PC from any folder; launch smoke test passes |
| TEST-001 | Engine render test (1080p60, trims, transition, text, PNG alpha, A/V, non-destructive) | L | P0 | — | DONE (Linux + Windows CI) | `tests/engine/test_render_pipeline.py` 8/8 pass on Linux MLT 7.43; Windows run in CI |
| TEST-002 | MLT service inventory on Windows (frei0r, LADSPA, movit, OpenCV, codecs) | L | P0 | CORE-003 | DONE (111 frei0r, 2 LADSPA, 0 movit; MSYS2 MLT built without OpenCV/movit) | `mlt-*.txt` artifacts reviewed; gaps listed in KNOWN_ISSUES |
| CORE-004 | Package missing effect plugins on Windows: build swh LADSPA plugins; build MLT with OpenCV (tracker) and movit, or accept CPU-only | L | P1 | TEST-002 | REVIEW (LADSPA done: 112 swh filters load on Windows CI, compressor/limiter/reverb/EQ verified; OpenCV module built and `opencv.tracker` loads on Windows CI; movit deferred, Alpha is CPU-only: MSYS2 builds MLT with `MOD_MOVIT=OFF` and has no movit package, upstream marks GPU mode experimental, and an unsupported GPU mode already falls back to CPU with a message) | Upstream filters for reverb/delay/limiter/compressor/EQ and motion tracker load on Windows |
| TEST-003 | Alpha acceptance run (28-step checklist) on owner PC | L+U+E | P0 | CORE-003 | BACKLOG | `ACCEPTANCE_CRITERIA.md` filled with results |
| DIST-001 | Installer + automatic updates (owner request 2026-12-08, after Alpha): install once on the owner PC, new versions arrive without manual zip downloads. Candidate: signed GitHub Releases + an updater that downloads only when a new release exists; no telemetry, only a release check; owner can turn it off | L | P1 | TEST-003 | REVIEW (owner request 2026-12-09: Setup.exe in CI, updater in app; not code-signed yet, so Windows SmartScreen asks once) | Installed app updates itself from a new release on the owner PC; settings and projects survive; update can be disabled |
| UI-001 | Home screen: New Project (presets list), Open Project, Recent Projects | U | P0 | CORE-002 | REVIEW | Upstream start screen already has New Project + Recent Projects + Open. Added “Patti'studio Presets” section (1080p60/30/24, 2160p60, 1080×1920p60, 1080×1080p30; Custom = manual) and default 1080p60. Verify on Windows |
| UI-006 | Home / Project Launcher after owner reference 2026-12-09 (`design/reference-home-2026-12-09.png`): left New Project / Open Project / Home, recent projects list (thumbnail, name, path, modified, duration, size) with search and sort, New Project presets 16:9, 9:16, 1:1, Custom (resolution, FPS, aspect); no slow animations | U | P1 | UI-001 | REVIEW | CI screenshot of the start screen; recent list from real files; presets create the right profile |
| UI-007 | Simple Export dialog after owner reference 2026-12-09 (layout like the owner's CapCut screenshots; no CapCut assets): name, export folder, resolution, bitrate (Recommended/Higher/Lower), codec, format, frame rate, audio on/off, duration and size estimate; the full Shotcut export panel stays under Advanced | U | P1 | RENDER-001 | REVIEW | CI export from the simple dialog plays; values map to the existing presets |
| UI-002 | Default Patti’studio layout — Premiere-like since 2026-12-09 (Media + Effect Controls left, Source/Program + Timeline right, meter beside timeline, Export button; Timeline panel locked, right-click Unlock; quick effects Motion/Opacity/Crop/Basic 3D; drag clip above/below to add a track) | U | P1 | CORE-002 | REVIEW | Fresh profile opens in this layout (layout version 5 migrates once); CI screenshots: layout, drag to V2, Motion quick effect |
| UI-003 | Remaining user-visible “Shotcut” strings → Patti’studio (keep upstream credits in About) | U | P1 | CORE-002 | REVIEW (strings in tr()/.ui/qsTr replaced; About credits Shotcut) | grep of UI strings; About shows Shotcut/MLT credits + GPL |
| UI-004 | Red/black/gray theme v1 (owner colors, UI_DESIGN_SYSTEM) | U | P1 | — | REVIEW | Default theme uses palette; CI screenshot; owner review |
| UI-005 | Premiere-style default shortcuts (KEYBINDINGS.md) | U | P1 | — | REVIEW (Ctrl+K, Ctrl+Shift+K, Q/W, =, Ctrl+Alt+V added; conflicts documented) | Changed defaults work; conflicts none; user rebinding still works |
| TIMELINE-001 | Free / Magnetic switch in timeline toolbar | U | P1 | — | REVIEW (ripple toggle renamed “Magnetic Timeline” with explanation; Ctrl+Shift+R since the Premiere keys) | Switch toggles ripple mode; state visible |
| RENDER-001 | Export presets: MP4 H.264 1080p60 default + NVENC variant; validate output | L | P0 | CORE-003 | REVIEW | Exported file plays in Windows player; ffprobe matches; NVENC tested on RTX 5060 |
| RENDER-002 | Validate export formats list (H.265, AV1, MOV, WebM, MOV alpha, GIF, MP3, WAV, PNG seq) | L | P2 | RENDER-001 | REVIEW (10/10 formats verified on Windows CI, 2026-12-08) | One verified file per format, recorded in test results |
| RENDER-003 | Disable editing during final render | L | P2 | — | REVIEW | Timeline locked while export job runs; unlocks on finish/cancel |
| RENDER-004 | Truthful render stats (FPS, frames, CPU, GPU if measurable) | L | P3 | — | REVIEW (frames + measured fps from melt progress; CPU/GPU not shown: no reliable per-job counter yet) | Values come from real counters |
| FX-001 | Verify priority effects available on Windows; build initial Patti’studio effect category with 5 presets (Camera Shake, RGB Split, Glitch, Glow, Vignette) | E | P1 | TEST-002 | REVIEW | Each applies in one click, 2–5 controls, renders in engine test |
| FX-002 | Basic transitions set (dissolve, wipe L/R, zoom, flash) checked | E | P1 | — | REVIEW | Drag between clips; export verified |
| FX-003 | Basic 3D filter (swivel, tilt, distance) — owner request 2026-12-09 | U+E | P1 | FX-001 | REVIEW | Filter in the Effects list; 0/0/0 keeps the picture; turned picture leaves transparent corners (`test_basic3d.py`) |
| FX-004 | Trending motion effects (owner request 2026-12-10, "like modern edits"): punch / pulse / beat-loop / out / slow / spin zoom, camera shake, impact shake, swing, white flash in/out, blur in/out, cinematic bars; Strength + Duration only, first folder of the Effects panel | E | P1 | FX-001 | REVIEW | `test_motion_presets.py` renders each kind with the bundled melt; CI adds Punch Zoom from the panel |
| FX-005 | Own particle overlays (owner request: fire, smoke, explosion, particles): 12 procedural Lottie overlays from `scripts/elements/make_overlays.py`, in Effects and Stickers > Overlays | E | P1 | — | REVIEW | CI renders every overlay with the bundled melt (contact sheet in the log) |
| UI-008 | Scrubby numbers (drag on a number to change it), magnet snap to every track with a guide line, crash-proof bigger effect preview, 540p default preview (owner report 2026-12-10) | U | P1 | — | REVIEW | CI: Scale scrubbed to 160 % and saved; magnet snap logged; preview renders in a melt process |
| WS-001 | Warspear plan step 1: colored marker keys 1-4 (Highlight, Skill, Comment, Match Start) | U | P0 | — | REVIEW | CI UI test presses 1-4 and logs the markers |
| WS-002 | Warspear plan step 2: Pixel Art Project mode (nearest neighbor in player and export, saved per project) | E | P0 | — | REVIEW | `tests/engine/test_pixel_art.py` (bundled melt) |
| WS-003 | Warspear plan step 3: YouTube 1080p60 / NVIDIA / 1440p presets in the simple Export window; VFR clips keep the existing convert offer | U | P0 | — | REVIEW | CI: Export window screenshot |
| WS-004 | Warspear plan step 4: combined presets anchored at the playhead (filter set + time offset + sound, one undo); Critical Hit, Impact Shake, Crit Pop; own synthesized sounds | E | P0 | — | REVIEW | CI UI test adds Critical Hit and logs the shift and the sound track |
| WS-005 | Warspear plan step 5: Zoom Focus filter (box on the player, eased zoom), Player Highlight and Skill Highlight presets; presets listed in the Effects panel | U | P0 | — | REVIEW | CI UI test adds Zoom Focus; highlight mask verified with melt locally |
| WS-006 | Warspear plan step 6: Speed Ramp and Freeze & Replay (timeremap time map from a few settings, anchored at the playhead, with sound) | E | P0 | — | REVIEW | `tests/engine/test_time_remap.py` (bundled melt) |
| WS-007 | Warspear plan step 7: game text templates (Kill Card, Text Callout, Damage Number, Match Card, Name Tag) at the playhead; saved filter sets keep the combo anchor | U | P0 | — | REVIEW | Templates rendered with melt locally (contact sheet); CI build |
| ANIM-001 | Verify keyframe easing list; 3 entrance + 3 exit animation presets as keyframe writers | E | P2 | — | REVIEW | Applied preset produces editable keyframes |
| AUDIO-001 | Volume, fades, normalize, limiter verified on Windows | E | P1 | CORE-004 | REVIEW (volume, fades, normalize, Peak Limiter verified on Windows CI) | Render test with measured loudness change |
| AI-001 | Store AI API key in Windows Credential Manager instead of QSettings | L | P2 | — | REVIEW | Key not present in registry/INI; unit test for storage wrapper |
| DOC-001 | Project documentation set | L | P0 | — | DONE | Files listed in AGENTS.md exist and match implementation |

## Backlog (later versions; not exhaustive)
TIMELINE-002 tool modes (Selection/Razor/Track Select Forward/Hand/Zoom done 2026-12-09, REVIEW) · TIMELINE-003 Rolling/Slip/Slide tools (Ripple, Rolling Edit, Slip, Slide done 2026-12-09, REVIEW; reference: Kdenlive) ·
TIMELINE-004 effect tracks + colored track kinds (kinds, colors, Add Graphics/Effects Track done 2026-12-09, REVIEW) · TIMELINE-010 Nest (behavior in TIMELINE_MODEL.md) ·
TOOLS-001 beat detection + markers · TOOLS-002 scene/silence/black detection (FFmpeg filters, suggest only; scene, silence and black frames done 2026-12-09 as markers, REVIEW) ·
TOOLS-003 timer source-time mode · TOOLS-004 privacy blur area · FX-010 effect library browser (favorites/recent/search) ·
FX-011 Radial Blur, Motion Blur (new) · ANIM-010 35-animation library · AUDIO-010 audio filter presets (radio, telephone, underwater, robot; done 2026-12-09 as filter sets, REVIEW) ·
AUDIO-011 SFX library (needs licensed assets) · RENDER-010 performance baseline on owner PC · AI-010 AI help panel scope.

EDIT-031 | REVIEW | E | Clip shelf, Head to Head sources, meme captions and still-image tools.
FX-012 | REVIEW | E | Cinematic transition paths, keyboard discovery and lower preview overhead.
TOOLS-014 | REVIEW | E | Selectable tournament, editorial, cinematic and creator looks for gaming templates.
TOOLS-013 | REVIEW | E | Timeline Region Mask, character tool discovery and broadcast templates.
TOOLS-012 | REVIEW | E | Moving character matte quality and Saved Cuts selection workflow.
