# Keybindings

Goal (DES-009.e): Premiere Pro–inspired defaults, fully configurable.
Upstream Shotcut already has a configurable shortcut editor
(*Settings → Keyboard Shortcuts*, `actionKeyboardShortcuts`). Patti’studio work is to
change **defaults**, not to build a new system (task UI-005).

“Current” = upstream Shotcut default verified in source (`app/src/docks/timelinedock.cpp`,
`app/src/mainwindow.cpp`, 2026-12-08). “Target” = Patti’studio default.

| Action | Premiere-style target | Current (Shotcut) | Status |
|---|---|---|---|
| Undo | Ctrl+Z | Ctrl+Z | OK |
| Redo | Ctrl+Y (also Ctrl+Shift+Z) | Ctrl+Y on Windows | OK |
| Play/Pause | Space | Space | OK |
| Shuttle reverse/stop/forward | J / K / L | J / K / L | OK |
| Mark In / Out | I / O | I / O | OK |
| Split at playhead (Add Edit) | Ctrl+K | S | Change; keep S as secondary |
| Split all tracks | Ctrl+Shift+K | Shift+S | Change |
| Selection tool | V | — (no tool modes) | Needs tool modes (TIMELINE-004) |
| Razor tool | C | — | Needs tool modes |
| Ripple trim previous/next edit to playhead | Q / W | “Ripple Trim Clip In/Out” actions exist; default key not verified | Assign Q / W |
| Ripple (magnetic) mode toggle | — (Patti’studio switch) | Ctrl+R | Keep; expose as Free/Magnetic switch |
| Add video / audio track | — | Ctrl+I / Ctrl+U | Keep unless Import needs Ctrl+I |
| Ripple delete | Shift+Delete | Shift+Delete, Shift+Backspace, X | OK |
| Delete (lift) | Delete / Backspace | Delete / Backspace, Z | OK |
| Add marker | M | M | OK |
| Next/previous marker | Shift+M / Ctrl+Shift+M | `<` / `>`, Ctrl+Shift+M … | Review |
| Zoom in / out timeline | = / - | + / - (also Ctrl+= / Ctrl+-) | Add `=` |
| Zoom to fit | \\ | 0 | Change, keep 0 |
| Snapping toggle | S | Ctrl+P (snap) | Conflicts with split; decide in UI-005 |
| Copy / Paste / Cut | Ctrl+C / Ctrl+V / Ctrl+X | same | OK |
| Paste attributes | Ctrl+Alt+V | “Apply copied filters” action (no default) | Add |
| Nudge clip 1 frame | Alt+Left / Alt+Right | `,` / `.` | Add Premiere keys |
| New project | Ctrl+Alt+N | Ctrl+N (new) | Review |
| Save / Save As | Ctrl+S / Ctrl+Shift+S | same | OK |
| Import | Ctrl+I | Ctrl+O (open file) | Review (Ctrl+I = Add Video Track upstream) |
| Export | Ctrl+M | Ctrl+E (Export Video) | Change |

Rules: every changed default is listed here; conflicts are resolved in this file
before code changes; users can always rebind in the shortcut editor.
