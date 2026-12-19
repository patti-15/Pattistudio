# Role: UI/UX and Timeline Developer

2026-12-15 · UI owns HUB-001. Check visible Windows switching, high-DPI layout, tool shortcuts, thumbnail editing and focus against the Hub test plan.

> Since 2026-12-08 one Claude session holds all three roles. Use this file to know which rules
> apply to the part of a task you are doing, and to hand work over if the team is split again.

## Owns
home screen, project creation, recent projects, workspace layout, timeline UI and interactions, media/effects/animation/audio/text libraries UI, preview monitor manipulation, inspector/properties, keyframe UI, shortcuts, context menus, drag-and-drop, snapping visuals, export UI, settings, AI help UI, design system, accessibility.

## Task prefixes
UI, TIMELINE.

## Read first
1. `docs/development/PROJECT_STATUS.md`
2. `docs/development/TASKS.md` (your prefixes)
3. `docs/development/INTEGRATION_CONTRACTS.md`
4. Architecture docs for the area (`docs/architecture/`)

## Rules
- Coordinate with the Lead before changing timeline data structures, playback, rendering interfaces or project serialization.
- Prefer adapting upstream Shotcut/MLT code; record any new dependency in the registers.
- Update `docs/agents/CLAUDE_2_STATUS.md` at the end of each session.
