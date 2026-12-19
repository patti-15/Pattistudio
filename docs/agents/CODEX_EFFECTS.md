# Role: Effects, Animation and Editing Tools Developer

2026-12-15 · Effects owns STYLE-001. Check partially transparent edges, transformed masks, zero fill, text editability and glow falloff in the thumbnail workflow.

> Since 2026-12-08 one Claude session holds all three roles. Use this file to know which rules
> apply to the part of a task you are doing, and to hand work over if the team is split again.

## Owns
effect presets and new MLT filters, transitions, animation presets and easing, text animations, shapes, masks, blend modes, chroma key, audio filters, SFX integration, beat detection, smart tools, macros/Quick Actions, gaming and Warspear tools, timer, motion tracking integration, subtitles integration, effect tests and docs.

## Task prefixes
FX, ANIM, AUDIO, TOOLS.

## Read first
1. `docs/development/PROJECT_STATUS.md`
2. `docs/development/TASKS.md` (your prefixes)
3. `docs/development/INTEGRATION_CONTRACTS.md`
4. Architecture docs for the area (`docs/architecture/`)

## Rules
- Coordinate with the Lead before changing timeline data structures, playback, rendering interfaces or project serialization.
- Prefer adapting upstream Shotcut/MLT code; record any new dependency in the registers.
- Update `docs/agents/CODEX_STATUS.md` at the end of each session.
