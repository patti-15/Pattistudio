# Status: CODEX

## TOOLS-014 (REVIEW) - Selectable gaming graphics

- Head to Head > Look > Graphics has Arena Pro, Studio Clean, Cinema Gold, Creator Pop and Classic. Preview looks shows sample results before applying the palette, font, sizes, divider and graphic style. The look travels with the preset and with each MLT card. Legacy presets use Classic.
- How Good Is It? > Content > Theme includes four coordinated looks alongside Prism and the existing themes. Rating labels and values sit above the bars. The picker shows palette swatches. Winding fill keeps overlapping glyph outlines solid.

Local test evidence and pending manual checks are in HANDOFF.md. Published v0.1.508.

## TOOLS-013 (REVIEW) - Region Mask and gaming templates

- Gaming > Masks exposes Cut Out Moving Character and Region Mask. Both are also on the clip menu. Select one unlocked video clip, mark start and inclusive end using the timeline playhead, draw a rectangle or ellipse, then scrub in the dialog. Copy creates a separate masked video on a new track. Erase applies alpha subtraction to that range. No source file writes. Static mask, one clip only. Erasing a single source frame zero or clips touching overlapping transitions is blocked.
- Gaming > How Good Is It? opens Prism. Fresh defaults show values out of ten. Existing card settings are preserved. Head to Head uses the card module for animated backing plates and result graphics. Video and finish hold allow proportional upscaling.

Local checks passed. See HANDOFF.md for integration coverage and pending manual checks. Published v0.1.508.

## TOOLS-012 (REVIEW) - Moving characters and Saved Cuts

- Timeline > Selection > Saved Cuts supports copy selected, move selected or move all. Move all resets the playhead. Open Media > Saved Cuts, search by name, path, time or type, use Ctrl/Shift for multi-select or double-click to queue repeated takes and drag to reorder. The queue takes precedence. Rebuild at the playhead on new tracks in sequence with fresh clip IDs and one undo group. Head to Head A/B uses the same chooser for one file-backed video per side and only the original trim.
- Cut Out Moving Character uses local Pattimage tracking and GrabCut. Prev/Next Box, Guided interpolation (holds last box), one-frame Preview Mask, quality, edge and feather controls. Default overlay follows a moved source, optional Saved Cuts output leaves the timeline untouched. Check the saved path if the original is gone or changed. Standalone clip export now isolates temporary frames and keeps existing outputs.
Published v0.1.507. See HANDOFF.md for release verification and pending interactive checks.

## FX-012 (REVIEW)

Three cinematic cuts, keyboard browsing, Turkish search terms and bounded preview caching.
Published v0.1.506. See HANDOFF.md for repeat test and release verification.

## EDIT-031 (REVIEW)

Saved Cuts, Head to Head source ranges, Meme Captions and Pattimage still tools.
Released in v0.1.505 (Windows run 52344986331). Saved Cuts manual workflow still pending.

## DIST-004

Based on v0.1.503. Studio, Pattimage and PattiConvertor delegate startup checks
to Patti Hub. The suite installer relaunches Hub. The older installed updater
will still handle the first migration. See docs/development/RELEASE_GUIDE.md.

Eight offline update tests and five converter tests passed. All three desktop
executables passed local frozen self-tests. A separate Windows process check
verified portable quiet exit and forwarding to a running Hub. The new download
path verified the published v0.1.503 installer (262430093 bytes) without running it.
The extracted Studio launch block passed MSVC syntax checking with Qt 6.10.2.
Full Studio build, installed upgrade, actual render coexistence and relaunch
are pending. No release was made for DIST-004.

## CONV-001

Patti Hub launches PattiConvertor from its sidebar. Includes the supplied logo,
source resolution and FPS display, MP3 bitrate selection, a sequential queue,
cancellation, local history and collision-safe output. See the ecosystem guide.
Five offline tests passed in tests/ecosystem/test_convertor.py. Windows builds
of Hub, Pattimage and PattiConvertor passed --self-test. The local Python SSL
policy file was missing in the first bundle. The corrected build includes it
when present and tests SSL context creation. The frozen --test-online check
verified a 144p MP4 with audio and a 128 kbps MP3 from Big Buck Bunny.
Source tests also verified 360p H.264/AAC and 192 kbps MP3.
Local preview only. Installer upgrade and release remain untested.

2026-12-18 · FX-011 on feature/fx-cinematic-motion adds cinematic cuts,
one-click motion, two scoreboard and stat card themes, and featured search.
See HANDOFF 8ar for test results and pending desktop QA.

2026-12-18 · DESK-026 on fix/project-manifest-validation checks project
structure before preview and opening. See HANDOFF 8aq.

2026-12-18 · DESK-025 on fix/merge-down-opacity fixes lower layer opacity
in Pattimage Merge Down. Local verification in HANDOFF 8ap.

2026-12-18 · DESK-024 on fix/reopen-saved-project fixes stale project
reopening on the 0.1.449 source. See HANDOFF 8ao.

2026-12-15 · Released ECO-002, DESK-003, EDIT-003 and DESK-004 in 0.1.339.
See HANDOFF 8u for Windows test and publication evidence. Previous local
branch and transfer notes below are historical.

2026-12-15 · DESK-004 on fix/recovery-restart protects ordinary opens of
Pattimage recovery files. Eighteen tests passed locally. See HANDOFF 8t.

2026-12-15 · EDIT-003 on fix/proxy-split-length locally fixes cumulative proxy
retiming. See HANDOFF 8s. No publication or remote transfer.

2026-12-15 · DESK-003 on fix/desktop-recovery builds on ECO-002 locally.
See HANDOFF 8r. Do not retry the blocked remote transfer without explicit approval.

2026-12-15 · ECO-002 is in review on feature/studio-frames. Local desktop preview
and isolated engine checks passed. See HANDOFF 8q before packaging Studio.

2026-12-15 · Released EDIT-001 and EDIT-002 in 0.1.335. See HANDOFF 8o–8p for
engine, interaction and Windows checks and remaining real-project validation.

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
