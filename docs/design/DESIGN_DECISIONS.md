# Design Decision Register

Source: Master Development Prompt v1.0, section 6 (owner's 130-question design process).

**Important limitation.** The prompt gives decisions grouped by question ranges
(e.g. “Decisions 18–26”), not one decision per question number, and the original
question wording is not in the repository. To avoid inventing a per-question
mapping, decisions are registered per **group** (`DES-001–008` …) with sub-items
`DES-018.a`, `DES-018.b`, …. The sub-item letter is our ordering, not an
original question number. If the owner provides the original 130-question list,
replace this with a one-row-per-question register.

Statuses: CONFIRMED · CONDITIONAL · DEFERRED · REJECTED · SUPERSEDED.
Full requirement text lives in `MASTER_DESIGN.md` (same section numbers).

| ID | Original Q | Decision (summary) | Status | Depends on | Notes |
|---|---|---|---|---|---|
| DES-001.a | 1–8 | Name Patti’studio; `pattistudio` for technical ids | CONFIRMED | — | Implemented in `app/src/main.cpp` |
| DES-001.b | 1–8 | Personal Windows editor, personal use only | CONFIRMED | — | |
| DES-001.c | 1–8 | Premiere workflow + CapCut simplicity, hybrid closer to Premiere | CONFIRMED | DES-009 | |
| DES-001.d | 1–8 | Ready-made effects with animated previews, one-click apply | CONFIRMED | DES-027 | |
| DES-001.e | 1–8 | Ready-made + manual keyframe animations; editable entrance/exit/loop/text | CONFIRMED | DES-037 | |
| DES-001.f | 1–8 | Full/partial video templates (low priority) | DEFERRED | — | V1 or later |
| DES-001.g | 1–8 | Built-in content libraries | CONFIRMED | — | |
| DES-001.h | 1–8 | Optional external AI integration | CONFIRMED | DES-082 | |
| DES-001.i | 1–8 | General interest in automated editing | SUPERSEDED | — | By rejection of automatic video generation (DES-082.l) |
| DES-009.a | 9–17 | Default layout: library left, preview center, properties right, timeline bottom | CONFIRMED | — | Shotcut docks re-arranged (UI-002) |
| DES-009.b | 9–17 | Modern, minimal, premium, original identity | CONFIRMED | — | `UI_DESIGN_SYSTEM.md` |
| DES-009.c | 9–17 | Free and Magnetic timeline modes with switch | CONFIRMED | — | Shotcut ripple mode = magnetic basis |
| DES-009.d | 9–17 | Effects as independent timeline blocks | CONFIRMED | DES-018.c | Shotcut Adjustment Clip |
| DES-009.e | 9–17 | Premiere-inspired configurable shortcuts | CONFIRMED | — | `KEYBINDINGS.md` |
| DES-009.f | 9–17 | Smart tools selected by dev team | CONFIRMED | — | |
| DES-009.g | 9–17 | Simple effect controls | CONFIRMED | — | |
| DES-009.h | 9–17 | Hover preview of effects on current video | CONFIRMED (when practical) | — | Tracked as conditional |
| DES-009.i | 9–17 | Undo Ctrl+Z / Redo Ctrl+Y | CONFIRMED | — | |
| DES-009.j | 9–17 | Photoshop-style history / branching | REJECTED | — | |
| DES-018.a | 18–26 | Unlimited dynamic tracks | CONFIRMED | — | Shotcut: ready |
| DES-018.b | 18–26 | Track types video/audio/text-graphics/effects with colors | CONFIRMED | — | |
| DES-018.c | 18–26 | Effect block scopes: composition, track, clip | CONFIRMED | — | |
| DES-018.d | 18–26 | Pro tool set (Selection … Zoom) | CONFIRMED | — | See matrix |
| DES-018.e | 18–26 | Speed: constant, curves, ramp presets | CONFIRMED | — | |
| DES-018.f | 18–26 | AI frame interpolation | REJECTED | — | |
| DES-018.g | 18–26 | Adjustment layers | CONFIRMED | — | |
| DES-018.h | 18–26 | Nest sequence; single primary timeline | CONFIRMED | — | Behavior doc required first (`TIMELINE_MODEL.md`) |
| DES-018.i | 18–26 | Monitor manipulation + guides + snapping | CONFIRMED | — | |
| DES-018.j | 18–26 | Split-screen templates | CONFIRMED | — | |
| DES-018.k | 18–26 | Copy/Paste Attributes | CONFIRMED | — | |
| DES-027.a | 27–36 | 25–50 effects, 10 categories, priority list | CONFIRMED | — | `EFFECT_CATALOG.md` |
| DES-027.b | 27–36 | 2–5 controls per effect | CONFIRMED | — | |
| DES-027.c | 27–36 | Overlapping effects | CONFIRMED | — | |
| DES-027.d | 27–36 | Combined-effect editor | REJECTED | — | |
| DES-027.e | 27–36 | Stretch/Loop/Hold duration behavior | CONFIRMED | — | |
| DES-027.f | 27–36 | Transitions (4 styles), drag between clips | CONFIRMED | — | |
| DES-027.g | 27–36 | Custom transitions from effect combinations | CONDITIONAL | — | |
| DES-027.h | 27–36 | Library: categories, search, favorites, recent, frequent | CONFIRMED | — | |
| DES-027.i | 27–36 | Beat detection, markers, snapping | CONFIRMED | — | |
| DES-027.j | 27–36 | Auto-distribute effects over music | REJECTED | — | |
| DES-027.k | 27–36 | Bundled assets, no marketplace | CONFIRMED | — | |
| DES-037.a | 37–47 | Entrance/exit/loop/combination animations, coexisting, arbitrary points | CONFIRMED | — | |
| DES-037.b | 37–47 | 35-animation initial library + separate text animations | CONFIRMED | — | `ANIMATION_CATALOG.md` |
| DES-037.c | 37–47 | Parameters duration/speed/intensity/direction | CONFIRMED | — | |
| DES-037.d | 37–47 | Manual keyframes for transform/opacity/basic | CONFIRMED | — | |
| DES-037.e | 37–47 | Mask/color/audio keyframes | CONDITIONAL | — | |
| DES-037.f | 37–47 | Easing presets | CONFIRMED | — | |
| DES-037.g | 37–47 | Full graph editor / Bezier handles | REJECTED | — | |
| DES-037.h | 37–47 | Motion blur as independent effect | CONFIRMED | — | |
| DES-037.i | 37–47 | Per-animation motion blur toggle | CONDITIONAL | — | |
| DES-037.j | 37–47 | Randomization | CONFIRMED | — | |
| DES-037.k | 37–47 | Staggered animation | CONDITIONAL | — | |
| DES-037.l | 37–47 | Animation utilities (Reverse … Scale Keyframes) | CONFIRMED | — | |
| DES-037.m | 37–47 | User preset management / authoring studio | REJECTED | — | Not prioritized |
| DES-048.a | 48–58 | Text properties | CONFIRMED | — | |
| DES-048.b | 48–58 | 10–20 text styles; text animations | CONFIRMED | — | |
| DES-048.c | 48–58 | Per-letter/word animation controls | REJECTED | — | Not required |
| DES-048.d | 48–58 | Shapes and shape properties | CONFIRMED | — | |
| DES-048.e | 48–58 | Masks (common shapes, feather, invert) | CONFIRMED | — | |
| DES-048.f | 48–58 | Custom polygon / animated mask points | CONDITIONAL | — | |
| DES-048.g | 48–58 | Blend modes | CONFIRMED | — | |
| DES-048.h | 48–58 | Chroma key controls | CONFIRMED | — | |
| DES-048.i | 48–58 | Asset formats (validate each) | CONFIRMED | — | |
| DES-048.j | 48–58 | PSD layers | REJECTED | — | |
| DES-048.k | 48–58 | Auto English subtitles, editable, styled, animated | CONFIRMED | — | |
| DES-048.l | 48–58 | Subtitle translation | REJECTED | — | |
| DES-048.m | 48–58 | Graphic templates General/Gaming/Warspear | CONFIRMED | — | |
| DES-048.n | 48–58 | Font marketplace / bundled fonts | REJECTED | — | |
| DES-059.a | 59–70 | Volume, mute, solo, pan | CONFIRMED | — | |
| DES-059.b | 59–70 | Mixer studio / routing | REJECTED | — | |
| DES-059.c | 59–70 | Simple beat markers; advanced detection as estimates | CONFIRMED / CONDITIONAL | — | |
| DES-059.d | 59–70 | 100–150 SFX with documented rights | CONFIRMED | — | Asset sourcing is a blocker (BLOCKERS.md) |
| DES-059.e | 59–70 | SFX browser workflow | CONFIRMED | — | |
| DES-059.f | 59–70 | Fades, crossfade; rhythm suggestions optional | CONFIRMED / CONDITIONAL | — | |
| DES-059.g | 59–70 | Normalize, Limiter, Ducking | CONFIRMED | — | |
| DES-059.h | 59–70 | Audio filter list | CONFIRMED | — | |
| DES-059.i | 59–70 | Complex audio chain; restoration suite | REJECTED | — | |
| DES-059.j | 59–70 | Local music import only | CONFIRMED | — | |
| DES-059.k | 59–70 | Waveform, volume keyframes, fade handles | CONFIRMED | — | |
| DES-059.l | 59–70 | Optional pitch preservation | CONFIRMED | — | |
| DES-059.m | 59–70 | Basic visualizers | CONFIRMED | — | |
| DES-059.n | 59–70 | Microphone recording | REJECTED | — | Not required (upstream feature may remain) |
| DES-071.a | 71–81 | Developer macros, Quick Actions panel | CONFIRMED | — | |
| DES-071.b | 71–81 | User macro language / recorder | REJECTED | — | |
| DES-071.c | 71–81 | Premiere-style context menus | CONFIRMED | — | |
| DES-071.d | 71–81 | Ready-made zoom animations; no Smart Zoom editor | CONFIRMED | — | |
| DES-071.e | 71–81 | Auto background styles | CONFIRMED | — | |
| DES-071.f | 71–81 | Batch property editing | CONFIRMED | — | |
| DES-071.g | 71–81 | Scene/silence/inactivity/black detection, suggest only | CONFIRMED | — | |
| DES-071.h | 71–81 | Named colored markers | CONFIRMED | — | |
| DES-071.i | 71–81 | YouTube chapters | REJECTED | — | Not required (upstream export may remain) |
| DES-071.j | 71–81 | Smart Replace Media | CONFIRMED | — | Short-media behavior to define |
| DES-071.k | 71–81 | Effect/animation search | CONFIRMED | — | |
| DES-071.l | 71–81 | Command palette | REJECTED | — | Not required |
| DES-071.m | 71–81 | Periodic autosave separate from undo | CONFIRMED | — | |
| DES-082.a | 82–93,119,122 | AI is supporting; core works offline | CONFIRMED | — | |
| DES-082.b | 82–93 | External provider via API key, persistent connection | CONFIRMED | — | |
| DES-082.c | 82–93 | No manual model management | CONFIRMED | — | |
| DES-082.d | 82–93 | Secure credential storage rules | CONFIRMED | — | Upstream stores key in QSettings → AI-001 |
| DES-082.e | 82–93 | AI help panel | CONFIRMED | — | |
| DES-082.f | 82–93 | AI timeline modification | CONDITIONAL | — | |
| DES-082.g | 82–93 | No unrestricted FS access; consent for media upload | CONFIRMED | — | |
| DES-082.h | 82–93 | Motion tracking + attachments | CONFIRMED | — | |
| DES-082.i | 82–93 | Chroma key required; AI BG removal optional/preferred | CONFIRMED / CONDITIONAL | — | |
| DES-082.j | 82–93 | Auto English subtitles | CONFIRMED | — | |
| DES-082.k | 82–93 | Auto Reframe (centering/resizing) | CONFIRMED | — | |
| DES-082.l | 82–93 | Generative/auto-highlight/enhancement AI list | REJECTED | — | |
| DES-094.a | 94–102 | General editor + gaming tools | CONFIRMED | — | |
| DES-094.b | 94–102 | Scaling modes (Pixel Perfect conditional) | CONFIRMED / CONDITIONAL | — | |
| DES-094.c | 94–102 | Timer tool incl. speed-aware source-time mode | CONFIRMED | — | |
| DES-094.d | 94–102 | Tournament graphics | CONFIRMED | — | |
| DES-094.e | 94–102 | Character/item highlights, attachable to tracking | CONFIRMED | — | |
| DES-094.f | 94–102 | Statistics graphics; animated charts conditional | CONFIRMED / CONDITIONAL | — | |
| DES-094.g | 94–102 | UI privacy blur/pixelate | CONFIRMED | — | |
| DES-094.h | 94–102 | Replay templates / tool / manual fallback | CONDITIONAL | — | |
| DES-094.i | 94–102 | Gaming library + Warspear category, authorized assets | CONFIRMED | — | |
| DES-094.j | 94–102 | Project presets list | CONFIRMED | — | |
| DES-103.a | 103–116 | Preview resolutions | CONFIRMED | — | |
| DES-103.b | 103–116 | Proxies (manual + recommendation) | CONFIRMED | — | |
| DES-103.c | 103–116 | HW decode/encode/GPU effects verified separately | CONFIRMED | — | |
| DES-103.d | 103–116 | Manual pre-render; idle caching | CONFIRMED / CONDITIONAL | — | |
| DES-103.e | 103–116 | Export formats list | CONFIRMED | — | |
| DES-103.f | 103–116 | Simple export UI; editing disabled while rendering | CONFIRMED | — | |
| DES-103.g | 103–116 | Truthful render screen | CONFIRMED | — | |
| DES-103.h | 103–116 | Cache management | CONFIRMED | — | |
| DES-103.i | 103–116 | Relink; folder search for other missing media | CONFIRMED / CONDITIONAL | — | |
| DES-103.j | 103–116 | Reference media; Collect Files | CONFIRMED | — | |
| DES-103.k | 103–116 | Performance modes | CONFIRMED | — | |
| DES-103.l | 103–116 | 1080p60 multi-track target; 4K export target | CONFIRMED | — | Hardware to be confirmed |
| DES-117.a | 117–130 | Foundation by research | CONFIRMED | — | ADR-0001: Shotcut fork (owner approved 2026-12-08) |
| DES-117.b | 117–130 | Maximize open-source reuse | CONFIRMED | — | |
| DES-117.c | 117–130 | Home: New/Open/Recent | CONFIRMED | — | |
| DES-117.d | 117–130 | English UI | CONFIRMED | — | |
| DES-117.e | 117–130 | Portable or installer by suitability | CONFIRMED | — | Portable folder for Alpha |
| DES-117.f | 117–130 | Manual updates | CONFIRMED (Alpha) | — | `SHOTCUT_NOUPGRADE`. 2026-12-08 owner asked for installer + automatic updates later, low priority (DIST-001) |
| DES-117.g | 117–130 | Priority: core → stability → effects/polish | CONFIRMED | — | |
| DES-117.h | 117–130 | Team: Claude 1, Claude 2, Codex | SUPERSEDED | — | 2026-12-08: one Claude session holds all roles |
| DES-117.i | 117–130 | First-week usable Alpha | CONFIRMED | — | |
| DES-117.j | 117–130 | Testing scope | CONFIRMED | — | |
