# Conditional Features

Approved only if integration is inexpensive. They must never delay the core editor.
“Final decision” is filled when the item is implemented or dropped.

| Feature | Preferred solution | Minimum fallback | Complexity | Dependencies | Recommendation | Final decision |
|---|---|---|---|---|---|---|
| Advanced mask editing (custom polygon, animated points) | Upstream `mask_shape` / Glaxnimate-drawn masks with keyframes | Rectangle/circle/linear masks with feather + invert (upstream `mask_*`) | Medium | MLT mask filters, Glaxnimate | Use upstream simple masks for Beta; evaluate Glaxnimate masks after | — |
| Advanced keyframe properties (mask, color, audio) | Expose upstream keyframeable params (many MLT filters already `animation: yes`) | Position/scale/rotation/opacity + volume keyframes | Low–Medium | Keyframes dock | Likely cheap: enable per filter as catalog grows | — |
| Per-animation Motion Blur | Animation preset adds a motion-blur filter bound to its transform | Independent Motion Blur effect | Medium | Effect system | Fallback first | — |
| Staggered animation | Offset preset start per selected clip | None | Low | Batch apply | Do with animation presets if trivial | — |
| AI timeline editing | Upstream MCP server tools with allow-listed, undoable operations | Read-only AI help | Medium | `app/src/mcp/`, AI-001 | Review upstream MCP tool permissions first | — |
| AI image BG removal | Local model run as a job with automatic download | Chroma key | Medium–High | ONNX runtime or similar | After V1 core | — |
| AI video BG removal | Same, per frame, cached as proxy | Chroma key | High | GPU | Defer | — |
| Pixel Perfect scaling | Nearest-neighbour scale option in Size/Position filter | Standard scaling | Low | MLT `rescale` interpolation | Check MLT interpolation prop | — |
| Animated statistics charts | QML/Glaxnimate templates with editable values | Static comparison graphics | Medium | Template system | Templates first | — |
| Replay templates | Preset: freeze + slow speed + label overlay | Manual replay | Low–Medium | Speed, text | After gaming tools | — |
| Auto-discover other missing media | Upstream relink + search chosen folder by filename | Manual relink each file | Low | `mltxmlchecker.cpp` | Check upstream behavior | — |
| Hover preview of effects | Temporary filter on preview producer, discarded on leave | Animated thumbnail preview | Medium | Player, filter list | Investigate in UI work | — |
| Custom transitions from effect combos | Transition = luma/mix + effects on both sides | Built-in transitions | Medium | Effect system | Defer | — |
| Idle-time caching | Background pre-render of marked ranges | Manual pre-render | Medium–High | Render pipeline | Defer | — |
| Advanced beat detection (kick/snare/bass) | Spectral onset detection with confidence | Simple beat markers | Medium | FFT (FFTW already a dep) | After simple beats | — |
| Rhythm transition suggestions | Suggest at beat markers | None | Low | Beat markers | After beats | — |
