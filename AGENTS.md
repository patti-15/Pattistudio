# AGENTS.md — Patti’studio shared rules

Entry point for every development agent (Claude, Codex, others).
`app/AGENTS.md` and `app/CLAUDE.md` are **upstream Shotcut** instructions for the
code inside `app/`; follow them for code style there, and this file for project rules.

## Mandatory rules

For the independent Hub and Pattimage preview see docs/ecosystem/MASTER_ECOSYSTEM.md.
Keep video regressions and preview tests separate. Preserve the three existing roles.
Release approval applies to one update at a time. See HANDOFF 8m.

1. The project owner (Kerem) decides product scope. Do not add rejected features
   (`docs/design/OUT_OF_SCOPE.md`) or promote conditional ones without approval.
2. Talk to the owner in **Turkish**. UI text, code identifiers and docs are **English**.
3. Never claim a test, build or benchmark you did not run. No fake progress,
   fake renders or invented numbers. Incomplete work is labelled incomplete.
4. Non-destructive editing: never modify source media.
5. Prefer reusing upstream Shotcut/MLT code over writing new systems.
6. Never commit credentials, large media, builds, caches or proxies.
7. Keep upstream-merge cost low: small, focused changes in `app/`; mark
   Patti’studio-specific blocks with a `// Patti'studio:` comment.

## Reading order

1. `docs/development/PROJECT_STATUS.md` (always)
2. Your role file in `docs/agents/`
3. `docs/development/TASKS.md` (your task)
4. The architecture doc the task touches (`docs/architecture/`)
5. `docs/design/MASTER_DESIGN.md` only for the section you implement

## Roles (see `docs/agents/`)

| Role | Owns |
|------|------|
| Lead (Claude 1) | engine, MLT, playback, render/export, project format, CI, integration |
| UI/UX (Claude 2) | QML/Qt UI, timeline interaction, panels, design system, shortcuts |
| Effects (Codex) | filters, presets, transitions, animations, audio tools, gaming tools |

Currently **one Claude session holds all three roles** (owner instruction, 2026-12-08).

## Build and test

```bash
cmake -S app -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DWINDOWS_DEPLOY=OFF -DSHOTCUT_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 tests/engine/test_render_pipeline.py --melt <path-to-melt>
```

Windows is built and tested by `.github/workflows/windows-build.yml`.
Details: `docs/development/BUILD_GUIDE.md`.

## Git

- Branches: `main` (stable), `develop`, `feature/<area>-<topic>`, `fix/<topic>`.
- Never force-push shared branches; never reset or delete another agent's work.
- One task per branch; commit message starts with the task ID (`CORE-003: …`).
- Upstream updates: `git subtree pull --prefix=app https://github.com/mltframework/shotcut.git master --squash`
  (Lead only, on its own branch).

## Tasks and handoff

- Work only on a task in `TASKS.md`. Set it `IN_PROGRESS` with your role.
- DONE only when acceptance criteria are verified and evidence is linked.
- Update your status file in `docs/agents/` at the end of a session.
- Transfers use `docs/agents/HANDOFF_PROTOCOL.md`. Never put secrets in handoffs.

## Prohibited

Accounts, payments, cloud sync, telemetry, marketplaces, auto video generation,
generative AI media, bundling Adobe/CapCut/unlicensed assets or game assets
without authorization, uncontrolled AI file access, major dependency upgrades
without the Lead.
