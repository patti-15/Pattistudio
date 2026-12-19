# Coding Standards

- Code in `app/` follows upstream conventions (`app/AGENTS.md`): `m_` members, PascalCase classes,
  camelCase methods, new-style `connect`, clang-format 14 style.
- Mark Patti’studio-specific changes in upstream files with `// Patti'studio:` comments; keep them small.
- Prefer new files (filters, presets, dialogs) over modifying core upstream files.
- English identifiers, comments and UI strings. User-facing name: “Patti’studio” (U+2019);
  technical identifiers: `pattistudio`.
- Every editing operation goes through a `QUndoCommand`.
- Never modify source media; never write secrets to settings files, projects or logs.
- Tests: add Qt tests under `app/tests` for logic; engine tests under `tests/engine` for render behavior.
- Commits: `TASK-ID: summary`; one task per branch.
