# Patti’studio — Master Design

Consolidated product specification from the owner's 130-question design process
(Master Development Prompt v1.0, section 6). Later, more specific decisions
override earlier ones. Status keys:

- **M** Mandatory — required for the version noted.
- **C** Conditional — only if integration is inexpensive; see `CONDITIONAL_FEATURES.md`.
- **D** Deferred — wanted, scheduled after the Alpha/Beta noted.
- **R** Rejected — do not build; see `OUT_OF_SCOPE.md`.

Version tags: A1 = Alpha 0.1, A2 = Alpha 0.2, B = Beta, V1 = 1.0.

## 1. Identity (Q1–8)

| Requirement | Status | Ver |
|---|---|---|
| Name “Patti’studio”; technical id `pattistudio` | M | A1 |
| Personal Windows video editor, personal use only | M | A1 |
| Premiere Pro–inspired workflow, hybrid UI closer to Premiere | M | A2 |
| CapCut-inspired simplicity, one-click effects with animated previews | M | B |
| Ready-to-use effects prioritized over automated video generation | M | B |
| Ready-made + manual keyframe animations | M | A1 (manual), B (library) |
| Editable entrance/exit/loop/text animations | M | B |
| Built-in content libraries | M | B |
| Full and partial video templates | D | V1 (low priority) |
| Optional external AI integration | M (optional feature) | V1 |
| Automated video generation | R | — |

## 2. Interface and workflow (Q9–17)

| Requirement | Status | Ver |
|---|---|---|
| Layout: library left, preview center, properties right, multi-track timeline bottom, toolbar, clear Export | M | A2 |
| Modern, minimal, premium, original visual identity; consistent icons; no copied branding | M | A2 |
| Free timeline and Magnetic timeline with a clear switch | M | A2 |
| Visual effects as independent timeline blocks | M | A2 |
| Premiere-inspired default shortcuts, configurable | M | A1 (core keys), A2 (editor) |
| Smart editing tools chosen by dev team | M | B |
| Simple effect controls | M | B |
| Hover preview of effects on current video (non-destructive) | C | B |
| Undo Ctrl+Z / Redo Ctrl+Y | M | A1 |
| Photoshop-style history / project branching | R | — |

## 3. Timeline and editing (Q18–26)

| Requirement | Status | Ver |
|---|---|---|
| Dynamic track count, no low fixed limit | M | A1 |
| Track types: video, audio, text/graphics, effects; distinct colors and controls | M | A2 |
| Effect block scopes: whole composition, selected track, selected clip | M | A2 |
| Tools: Selection, Razor, Ripple, Rolling, Rate Stretch, Slip, Slide, Pen, Track Select, Hand, Zoom (rare ones in expandable menu) | M | A1 (Selection, Razor, Ripple), A2/B (rest) |
| Speed: constant, manual curves, ready-made ramp presets | M | A1 (constant), B (curves, presets) |
| AI frame interpolation | R | — |
| Adjustment layers | M | B |
| Nest sequence; one primary timeline; nests subordinate to it (behavior documented before implementation) | M | B |
| Preview monitor: move, scale, rotate, alignment/center guides, edge snapping, equal-spacing guides | M | A1 (move/scale), A2 (guides) |
| Configurable split-screen templates (position, size, spacing, border) | M | B |
| Copy/Paste Attributes | M | A2 |

## 4. Visual effects (Q27–36)

| Requirement | Status | Ver |
|---|---|---|
| 25–50 useful effects initially; extensible architecture | M | B |
| Categories: Camera, Distortion, Lighting, Blur, Retro, Particles, Color, Gaming, Image manipulation, Atmosphere | M | B |
| Priority effects: Camera Shake, Smooth Zoom, Impact Zoom, RGB Split, Glitch, Glow, Flash, Gaussian/Radial/Motion/Directional Blur, Vignette, Film Grain, VHS, Pixelate, Spotlight, Mirror, Focus Blur | M | A1 (≥1), B (catalog) |
| 2–5 meaningful controls per effect | M | B |
| Overlapping simultaneous effects | M | A1 |
| User-created combined-effect editor | R | — |
| Duration behavior: Stretch (default), Loop, Hold | M | B |
| Transitions: classic, modern, cinematic, gaming; drag between clips | M | A1 (basic), B (library) |
| Custom transitions from effect combinations | C | B |
| Library: categories, search, favorites, recent, frequently used | M | B |
| Beat detection, beat markers, snap to beats | M | B |
| Auto-distributing effects across music | R | — |
| All effect assets bundled; no marketplace | M | B |

## 5. Animation and keyframes (Q37–47)

| Requirement | Status | Ver |
|---|---|---|
| Entrance, exit, loop, combination animations; can coexist; extra animations at arbitrary points | M | B |
| Works on all applicable visual content | M | B |
| Library: 10 entrance, 10 exit, 10 loop, 5 combination (35) + separate text animations | M | B |
| Parameters: duration, speed, intensity, direction | M | B |
| Manual keyframes: position, scale, rotation, anchor (if supported), opacity, basic visual props | M | A1 (basic) |
| Mask, color, audio keyframes | C | B |
| Easing presets: Linear, Ease In/Out/In-Out + more | M | A2 |
| Full AE value/speed graph, manual Bezier handles | R | — |
| Premiere-style keyframe panel | M | A2 |
| Motion Blur: independent effect (minimum) | M | B |
| Per-clip/per-animation motion blur toggle | C | B |
| Randomization: start time, speed, direction, size, rotation | M | B |
| Staggered animation | C | B |
| Utilities: Reverse, Ping Pong, Mirror, Loop Count, Delay, Hold, Reset, Copy Keyframes, Scale Keyframes | M | B |
| User animation preset management, animation authoring studio | R (not prioritized) | — |

## 6. Text and motion graphics (Q48–58)

| Requirement | Status | Ver |
|---|---|---|
| Text: system fonts, size, color, outline, shadow, background, letter/line spacing, alignment | M | A1 (basic), A2 |
| 10–20 text styles | M | B |
| Text animations: entrance, exit, loop, combination | M | B |
| Per-letter/word animation controls | R (not required) | — |
| Shapes: rectangle, circle, line, arrow, star, polygon; fill, outline, gradient, shadow, rounded corners, animation | M | B |
| Masks: rectangle, circle, linear/common ready-made, feather, invert | M | B |
| Custom polygon masks, animated mask points | C | B |
| Blend modes (Normal, Multiply, Screen, Overlay, Add, Soft Light first) | M | B |
| Chroma key: picker, custom color, tolerance, edge softening, spill suppression | M | B |
| Assets: PNG, JPG, WebP, SVG, GIF, transparent video, PNG sequences, Lottie (validate each) | M | A1 (PNG/JPG), B (rest) |
| PSD layer import | R | — |
| Automatic English subtitles, editable, styles, animations | M | V1 |
| Subtitle translation | R | — |
| Graphic templates: General, Gaming, Warspear Online | M | V1 |
| Font marketplace / bundled font collection | R | — |

## 7. Audio and music (Q59–70)

| Requirement | Status | Ver |
|---|---|---|
| Volume, mute, solo, pan | M | A1 (volume, mute), A2 |
| Pro mixer studio, advanced routing | R | — |
| Beat detection: simple markers (default); advanced (strong beats, bass, kick, snare, transitions) shown as estimates | M / C | B |
| 100–150 SFX with documented usage rights; categories as listed | M | B |
| SFX workflow: drag-drop, hover preview, search, favorites, recent | M | B |
| Fade in/out, crossfade | M | A1 |
| Rhythm-compatible transition suggestions | C | B |
| Normalize, Limiter, Audio Ducking | M | B |
| Other restoration tools | R (not required) | — |
| Filters: Reverb, Echo, Distortion, Bass Boost, Radio, Telephone, Low/High Pass, Pitch Shift, Reverse, Underwater, Robot | M | B |
| Complex user-configurable audio chain | R | — |
| Music imported from user's computer only | M | A1 |
| Online music library / subscription | R | — |
| Waveform, direct volume adjust, volume keyframes, fade handles | M | A1 (waveform, volume), A2 |
| Optional pitch preservation on speed change | M | B |
| Basic audio visualizers | M | B |
| In-app microphone recording | R (not required) | — |

## 8. Macros and smart editing (Q71–81)

| Requirement | Status | Ver |
|---|---|---|
| Developer-created macros only; fixed Quick Actions panel | M | B |
| User macro language / recorder | R | — |
| Premiere-style context menus | M | A2 |
| Ready-made zoom animations (no Smart Zoom editor) | M | B |
| Auto background styles: blur, solid, gradient, image, mirrored | M | B |
| Batch edit compatible properties of multiple clips | M | B |
| Analysis: scene change, silence, inactivity, black frame — suggest only, never auto-delete | M | B |
| Named, colored markers | M | A1 |
| YouTube chapter generation | R (not required) | — |
| Smart Replace Media (keep effects, position, animations, adapt duration; defined short-media behavior) | M | B |
| Effect and animation search | M | B |
| Global command palette | R (not required) | — |
| Periodic autosave, separate from undo | M | A2 |

## 9. Artificial intelligence (Q82–93, Q119, Q122)

| Requirement | Status | Ver |
|---|---|---|
| Core editor works with no AI | M | A1 |
| External provider via user API key; persists until disconnected | M | V1 |
| No manual model download/maintenance for the owner | M | V1 |
| Credentials in OS credential store; never in source, project files, logs, screenshots, diagnostics | M | V1 |
| AI help panel (editing, app usage, effects, troubleshooting, tools) | M | V1 |
| AI timeline modification (only if straightforward, controlled) | C | V1 |
| No unrestricted filesystem access; media upload only with explicit consent | M | V1 |
| Motion tracking: track object, attach text/image/arrow/blur/mask | M | V1 |
| Chroma key (required); AI image BG removal (optional); AI video BG removal (preferred if reasonable) | M / C / C | B / V1 |
| Auto English subtitles, no model management burden | M | V1 |
| Auto Reframe: centering + resizing | M | V1 |
| Complex subject-aware reframe | R (not required) | — |
| AI must not block ordinary editing | M | V1 |
| Generated video/images/music/SFX, highlight selection, enhancement, upscaling, denoise, interpolation, auto color grading | R | — |

## 10. Gaming and Warspear Online (Q94–102)

| Requirement | Status | Ver |
|---|---|---|
| General editor with gaming tools; engine not hardcoded to Warspear | M | — |
| Scaling: normal; Pixel Perfect (if inexpensive); high-quality | M / C / M | B |
| Timer: stopwatch, countdown, start/end, pause, appearance, source-time mode (speed-aware; distinguishes source vs timeline time) | M | V1 |
| Tournament graphics: player cards, versus, brackets, scoreboards, leaderboards (editable) | M | V1 |
| Highlights: spotlight, outline, arrow, focus blur; optionally attached to tracked object | M | V1 |
| Statistics graphics; animated charts if inexpensive | M / C | V1 |
| Privacy: select area → blur/pixelate | M | B |
| Replay: templates if easy, else simple tool, manual fallback | C | V1 |
| Gaming library with separate Warspear category; original/authorized assets only | M | V1 |
| Project presets: 1080p60, 1080p30, 2160p60, 1080p24, 1080×1920p60, 1080×1080p30, manual | M | A1 |

## 11. Rendering and performance (Q103–116)

| Requirement | Status | Ver |
|---|---|---|
| Preview resolution Full, 1/2, 1/4, 1/8; never affects export | M | A2 (done 2026-12-09: Program monitor button) |
| Manual proxies; automatic proxy recommendation; export uses originals | M | B |
| HW decode, HW encode, GPU effects, CPU/GPU distribution — each verified separately | M | B |
| Manual pre-render; idle-time caching | M / C | B |
| Export: MP4 H.264 (A1), H.265, AV1, MOV, WebM, MOV+alpha, GIF, MP3, WAV, PNG sequence (each validated) | M | A1 / B |
| Simple export UI: resolution, FPS, format, quality, destination | M | A1 |
| Editing disabled during final render | M | A1 |
| Render screen: %, elapsed, ETA, cancel, render FPS, frame count, CPU, GPU (if measurable); no fabricated stats | M | A2 |
| Cache: automatic, manual cleanup, max size, location | M | B |
| Missing media relink dialog; search folder for other missing files | M / C | A2 |
| Projects reference media (no auto copy); Collect Files utility | M | B |
| Performance modes: Performance, Balanced, Quality | M | B |
| Target: 1080p60 editing, multiple tracks, common effects on owner's PC (RTX 5060 class, 32 GB, i5 class; to be confirmed) | M | A1 (measure) |
| 4K export (target); real-time 4K editing not guaranteed | M | B |

## 12. Application management (Q117–130)

| Requirement | Status | Ver |
|---|---|---|
| Technical foundation chosen by research (→ ADR-0001: Shotcut fork) | M | done |
| Maximize appropriate open-source reuse | M | — |
| Home screen: New Project, Open Project, Recent Projects | M | A1 |
| UI language English | M | A1 |
| AI help through connected provider | M | V1 |
| Distribution: portable or installer by technical suitability (→ portable folder for Alpha) | M | A1 |
| Updates: manual | M | A1 |
| Priority: core editing → stability → effects/polish | M | — |
| First-week objective: usable Alpha that edits a real YouTube video end to end | M | A1 |
| Testing: manual, automated, resolutions, long media, multiple tracks, effect combos, performance | M | A1+ |
