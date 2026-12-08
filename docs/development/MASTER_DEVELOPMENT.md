# Master Development Rules (from Master Development Prompt v1.0)

Condensed process rules. Product requirements are in `docs/design/MASTER_DESIGN.md`.

## Authority
- Owner (Kerem): product design, visual identity, features, release acceptance. Ask only for: major design or
  architecture changes, significant cost, sending media to external services, licensing risks, destructive
  operations, material scope changes.
- Development team: implementation, architecture, dependencies, testing, performance, task order,
  conditional-feature decisions.
- **Change 2026-12-08:** the three-agent plan (Claude 1, Claude 2, Codex) is executed by **one Claude
  session** holding all roles. Role documents stay so work can be split again later.

## Priorities
Correctness → reliability → editing usability → performance → visual quality → feature expansion.
Core editing first, stability second, advanced effects/polish afterwards.

## Workflow
Before a task: read PROJECT_STATUS, role file, TASKS, handoffs, architecture contract; check branch.
Before finishing: build, test, inspect diff, update docs + task status + agent status, commit, prepare review/handoff.

## Quality rules
- Every feature: design decision ref, task ID, owner role, approach, acceptance criteria, test evidence, docs.
- No UI-only placeholders marked complete, no fake progress, renders, metrics or test claims.
- Conditional features never delay the core; use fallbacks and document.
- Non-destructive editing; source media never modified.

## Resource discipline
Small tasks; read status docs first; reuse verified findings; focused tests during work, broad tests at milestones;
no stylistic rewrites; save complete state before usage limits.

## Communication
Owner: Turkish, concise, milestone reports (done, tested, failed, blockers, remaining, deviations).
UI, code identifiers, docs: English.

## Security and licensing
Dependency + license registers maintained; no Adobe/CapCut/unlicensed/unauthorized game assets;
credentials only in OS credential store; no private media to AI providers without explicit approval.
