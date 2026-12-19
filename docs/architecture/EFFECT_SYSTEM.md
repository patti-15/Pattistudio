# Effect System

## Contract (upstream)
An effect is an MLT filter service (C/C++ module, frei0r plugin, LADSPA, FFmpeg avfilter wrapper)
plus a folder `app/src/qml/filters/<id>/`:
- `meta.qml` — `Metadata { type, name, mlt_service, keywords, qml, vui, icon, keyframes {...} }`
- `ui.qml` — property controls bound to `filter.set/get`; keyframe support via `keyframes` parameters.
- `vui.qml` — optional on-preview handles.
Filter-sets (`app/filter-sets/`) are saved stacks of filters (usable for combo presets like VHS).

## Patti’studio rules
1. Prefer a preset over existing services; write an MLT filter only for real gaps.
2. 2–5 controls with plain names (Intensity, Speed, Direction, Color, Size); advanced params hidden.
3. Category and search keywords in `meta.qml`; Patti’studio effects carry `#pattistudio` keyword.
4. Duration behavior: Stretch default (keyframes relative to clip length); Loop/Hold where meaningful.
5. Each effect gets a render test (engine test scene) before it is marked DONE.
6. New MLT modules live in `engine/modules/` (to be created when first needed) and are built in CI.

## Effect blocks
Implemented with Adjustment Clips (see `TIMELINE_MODEL.md`).
