# Integration Contracts

## Upstream patch list (files changed in `app/` vs Shotcut `5364ad6b`)
Keep this list current; it is the checklist for `git subtree pull`.

| File | Change | Task |
|---|---|---|
| `app/src/main.cpp` | Organization/application name, display name “Patti’studio” | CORE-002 |
| `app/src/CMakeLists.txt` | Output name `pattistudio`; `SHOTCUT_NOUPGRADE` | CORE-002 |
| `app/packaging/windows/shotcut.rc.in` | Version-info strings | CORE-002 |
| `app/src/**` (10 files) | `qApp->applicationName()` → `QGuiApplication::applicationDisplayName()` in user-visible titles | CORE-002 |

## Contracts between roles
- **Timeline model** (Lead): `MultitrackModel` + `src/commands/` are the only way to mutate the
  timeline. UI code calls actions/commands, never MLT directly.
- **Effect contract** (Effects ↔ Lead): an effect = MLT service + `qml/filters/<id>/` folder (see
  `EFFECT_SYSTEM.md`). Effects never change the timeline model.
- **Effect controls** (Effects ↔ UI): 2–5 controls using upstream QML controls; category + keywords in `meta.qml`.
- **Project metadata**: Patti’studio properties use the `pattistudio:` prefix (`PROJECT_FORMAT.md`).
- **Track kinds**: `pattistudio:track_kind` ∈ {video, audio, graphics, effects} (planned, TIMELINE-004).
