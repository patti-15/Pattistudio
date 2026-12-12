# Timeline Model

## Current model (upstream, verified in source)
- Project = one MLT `tractor` (the main timeline) containing one `playlist` per track and
  `transition`s for compositing (video: blend/affine per track; audio: `mix`).
- Track kinds: video (V1…), audio (A1…). Text/graphics are clips on video tracks.
- Clip = playlist entry referencing a producer with `in`/`out` (frames). Gaps = `blank` entries.
- Clip filters attach to the clip's producer; track filters attach to the playlist; the tractor can
  hold master filters (whole composition).
- Same-track transitions are tractor-wrapped overlapping clips (luma/mix).
- **Adjustment Clip**: `color:0` producer with `shotcut:producer=adjustment` and `meta.fx_cut=1`
  placed on a video track; its filters apply to the composited tracks below for its duration (needs MLT ≥ 7.41).
- **Nested project clip**: an external `.mlt` file opened as a producer (“Open MLT Project As Clip (Nested)”).
- Ripple behavior: modes “ripple”, “ripple all tracks”, “ripple markers”.
- All edits go through `QUndoCommand`s → undo/redo.

## Patti’studio mapping (planned)
| Requirement | Mapping |
|---|---|
| Effect blocks (DES-009.d) | Adjustment Clips on dedicated *effect tracks* (video tracks tagged `pattistudio:track_kind=effects`, own color) |
| Scope = composition | adjustment clip on top effect track (affects all tracks below) |
| Scope = selected track | track filter, or adjustment clip directly above that track with blending limited to it (design spike needed) |
| Scope = clip | clip filter |
| Text/graphics track kind | video track tagged `pattistudio:track_kind=graphics` |
| Magnetic timeline | ripple mode on + gap closing on delete; Free = ripple off |

## Nested composition behavior (to be agreed before implementation — TIMELINE-010)
Requirement: one primary timeline; nests subordinate to it.
Proposal: “Nest” turns selected clips into a sub-tractor **embedded in the project file** (not a separate
`.mlt`), shown as one clip; double-click opens it in the same timeline panel with a breadcrumb back to
the main timeline; nests cannot be opened as standalone sequences or exported separately. Upstream's
external-file nesting stays available but is not the Patti’studio “Nest” feature.
