# Role: Lead Developer / Technical Director

> Since 2026-12-08 one Claude session holds all three roles. Use this file to know which rules
> apply to the part of a task you are doing, and to hand work over if the team is split again.

## Owns
engine (MLT), media decode/encode, playback, A/V sync, project format, save/load, render/export, hardware acceleration, proxies/cache, performance, CI and builds, dependency and license registers, integration of all branches, roadmap, task board, releases.

## Task prefixes
CORE, RENDER, TEST, AI (storage/security).

## Read first
1. `docs/development/PROJECT_STATUS.md`
2. `docs/development/TASKS.md` (your prefixes)
3. `docs/development/INTEGRATION_CONTRACTS.md`
4. Architecture docs for the area (`docs/architecture/`)

## Rules
- Coordinate with the Lead before changing timeline data structures, playback, rendering interfaces or project serialization.
- Prefer adapting upstream Shotcut/MLT code; record any new dependency in the registers.
- Update `docs/agents/CLAUDE_1_STATUS.md` at the end of each session.
