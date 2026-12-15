# Empatti brief — status and plan

Source: `docs/design/EMPATTI_BRIEF.md` (owner brief, Turkish, 2026-12-15).
The brief asks for Video, Image and Motion studios sharing one project. In this
repository they map to **Patti'studio** (`app/`, video), **Pattimage**
(`apps/`, image) and **Patti Hub**. A Motion studio does not exist yet; the
Stat Card, Scoreboard and the motion presets in Patti'studio cover parts of it.
Do not write a duplicate editor: extend these.

Status words: **Working** (in a release, tested), **Partial**, **Missing**.

## Status against the brief (2026-12-15)

| Brief area | Status | Where / notes |
|---|---|---|
| Multi-track timeline, split, ripple delete, link/unlink, markers, frame step, speed, nest, proxies | Working | Shotcut base + EDIT-001/002/003 |
| Keyframes for position, scale, rotation, opacity, volume | Working | FX-010 Properties keyframes; curves limited to MLT types |
| Visual Bézier curve editor, Bounce/Elastic/Back | Partial | Shotcut keyframe types exist; no Patti curve editor |
| Smooth/Punch Zoom, Freeze, Speed Ramp, Hit Flash, Shake, RGB, Glitch, Shockwave | Working | Effects browser, Game / Epic Trailer sections |
| Spotlight / Focus Blur on a chosen player, motion tracking | Partial | OpenCV tracker module built; no Spotlight preset |
| Transitions (fade, dissolve, zoom, whip, flash, glitch…) | Working | Cut transitions; Light Sweep / Mask Reveal missing |
| YouTube chapters from markers | Working (new) | Upstream File > Export > Chapters (.txt) + new Timeline > Markers > Copy YouTube Chapters (clipboard, warnings, unit test with the Ranger sample) |
| Beat detection, beat markers | Working | Mark Beats |
| Audio ducking, normalize, EQ, reverb | Partial | Shotcut filters; no one-click ducking |
| "Create thumbnail from this frame" (full-res frame to Pattimage) | Working | ECO-002 `frameexchange.cpp` |
| Layered thumbnail editor, selections (rect, ellipse, lasso, polygon, wand), brush, eraser, mask brush, expand/contract/feather | Working | Pattimage |
| Nearest Neighbor 8x icons beside smooth portraits | Working | `pixel` layer flag; acceptance 1 test |
| Layer styles: glow, stroke, shadow, inner glow/shadow, color/gradient overlay | Working | Pattimage engine |
| **Several glows on one layer, per-effect on/off, reorder, duplicate** | Working (new) | EMP-001, this round |
| Empatti glow presets (Empatti Green, Buff Green, Nerf Red, …) | Working (new) | EMP-001, scaled by canvas height / 720 |
| Bloom, Light Sweep, Rim Light, Vignette (colored), Directional Blur as layer effects | Working (new) | EMP-003; Bevel, Radial Blur, Chromatic Aberration still missing |
| Glow brightness / edge intensity, softness, two-color glow | Working (new) | EMP-002 |
| Typography: multi stroke/shadow, gradient text, per-word color, perspective | Partial | Text layer + styles; no per-word color |
| Thumbnail templates (How Good Is It?, VS, Amplification, Buff & Nerf, Bookless) | Partial | Pattimage templates exist; Empatti set missing |
| Mobile previews 320x180 / 160x90, duration badge, safe areas, A/B | Partial | "Thumbnail preview" exists; check badge / A/B |
| "Animate the thumbnail" into editable motion layers | Missing | Phase C |
| Class Rating generator | Partial | Stat Card (`stats` kind) with Before/After and "Arrows from the change" (EMP-005: ▲▲ / ▼▼ / ● from the data; brief acceptance 4 checked: 4 up, 1 neutral). Blue textured panel + yellow title band look not yet a preset |
| VS screen generator | Partial | Stat Card `versus` / `match` |
| Tournament scoreboard with timed events | Working | Scoreboard (BO3/BO5 bracket missing) |
| Buff & Nerf, Amplification counter, OCR | Missing | Phase C/D |
| Autosave, crash recovery, relink missing media | Working | DESK-003/004, Shotcut relink |

## Phases (proposed order)

- **A. Image effects (priority 10/10).** A1 done: effect stack (EMP-001).
  A2: Bloom, Light Sweep, Rim Light, Vignette / Colored Vignette, Directional
  Blur as layer effects; effect presets that save the whole stack with order.
  Glow is weak today: the blur radius equals the size, so most of the glow
  ends up at low alpha (a size 25 glow is ~10-35 % alpha 10-30 px out). Add the
  brief's controls (brightness / edge intensity, softness separate from size,
  inner/outer, gradient) and compare against owner thumbnails.
- **B. Video quick wins.** YouTube chapters from markers (copy text, Ranger
  sample as test data); Spotlight / Focus Blur preset; Light Sweep and Mask
  Reveal transitions.
- **C. Generators.** Rating before/after arrows (green up, red down, neutral
  circle, not color-only) in Stat Card; VS screen fields (books, class, team
  color); Buff & Nerf; Empatti thumbnail templates in Pattimage.
- **D. Motion link.** "Animate thumbnail": export Pattimage layers as separate
  PNG layers plus a Patti'studio scene with editable keyframes; linked vs
  independent copy.
- **E. Later.** Amplification counter with OCR suggestions, highlight hints.

## EMP-001 — effect stack (done 2026-12-15)

- `apps/pattimage/engine.py`: effect keys `"Outer Glow"`, `"Outer Glow #2"`…;
  optional `"on": false`; `Layer.ordered` (True = the dict order is the
  drawing order, later entries draw over earlier ones; False = older documents
  keep the fixed order of kinds). `GLOW_PRESETS`, `glow_preset()`.
- `apps/pattimage/dialogs.py` `Styles`: list of effects with checkboxes, Add
  effect menu (kinds + Glow presets), Duplicate, Delete, Up, Down, Clear all.
- Project format stays version 1; older files load unchanged.
- Tests: `tests/ecosystem/test_effect_stack.py` (acceptance 1 and 2 of the
  brief, order, on/off, validation, presets) and the updated
  `test_editor.py`; both run in `apps/package_preview.py` (Windows CI).

## EMP-002 / EMP-003 (2026-12-15)

- Glow: optional `intensity` (% alpha gain), `softness` (blur radius as % of
  size) and `end` (far color) on Outer and Inner Glow. Effects without them draw
  as before; the dialog fills in legacy values. New glows default to intensity
  160 / softness 45 (stronger edge, tighter falloff). Checked: an old document
  with every original kind renders byte-identical with the 6da59f8 engine.
- New kinds appended to `STYLES`: Bloom (Screen), Light Sweep (Screen),
  Rim Light (Screen; angle 0 = from the right, 90 = from the top), Vignette
  (color + size + softness, so also the colored vignette), Directional Blur
  (premultiplied line kernel, blurs alpha too). Sweep, Rim and Vignette draw
  only inside the layer's own pixels and need no padding (`INSIDE_ONLY`).
- Still missing from the brief's list: Bevel & Emboss, Radial Blur,
  Chromatic Aberration, light sweep animation (Motion phase).
