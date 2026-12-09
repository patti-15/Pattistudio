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
| Redo | Ctrl+Y (also Ctrl+Shift+Z) | Ctrl+Y and Ctrl+Shift+Z on Windows (Patti'studio adds Ctrl+Shift+Z) | OK |
| Play/Pause | Space | Space | OK |
| Shuttle reverse/stop/forward | J / K / L | J / K / L | OK |
| Mark In / Out | I / O | I / O | OK |
| Split at playhead (Add Edit) | Ctrl+K | S | **Done**: Ctrl+K, S |
| Split all tracks | Ctrl+Shift+K | Shift+S | **Done**: Ctrl+Shift+K, Shift+S |
| Selection tool | V | — (no tool modes) | **Done** (TIMELINE-002) |
| Razor tool | C | — | **Done** (TIMELINE-002) |
| Hand tool | H | — | **Done** (TIMELINE-002) |
| Zoom tool | Z | — | **Done** (TIMELINE-002); Lift loses Z |
| Ripple trim previous/next edit to playhead | Q / W | Shift+I / Shift+O | **Done**: Q, Shift+I / W, Shift+O |
| Magnetic / Free timeline toggle | — (Patti’studio switch) | Ctrl+R (“Ripple”) | **Done**: renamed “Magnetic Timeline”, Ctrl+R |
| Add video / audio track | — | Ctrl+I / Ctrl+U | Keep unless Import needs Ctrl+I |
| Ripple delete | Shift+Delete | Shift+Delete, Shift+Backspace, X | OK |
| Delete (lift) | Delete / Backspace | Delete / Backspace, Z | **Done**: Delete / Backspace (Z is the Zoom Tool) |
| Add marker | M | M | OK |
| Next/previous marker | Shift+M / Ctrl+Shift+M | `<` / `>`, Ctrl+Shift+M … | Review |
| Zoom in / out timeline | = / - | + / - | **Done**: +, = / - |
| Zoom to fit | \\ | 0 | Keep 0 — `\\` is Loop in the player |
| Snapping toggle | S | Ctrl+P (snap) | Conflicts with split; decide in UI-005 |
| Copy / Paste / Cut | Ctrl+C / Ctrl+V / Ctrl+X | same | OK |
| Paste attributes | Ctrl+Alt+V | “Apply Copied Filters” (no default) | **Done**: Ctrl+Alt+V |
| Nudge clip 1 frame | Alt+Left / Alt+Right | `,` / `.` | Keep — Alt+arrows are Skip Previous/Next in the player |
| New project | Ctrl+Alt+N | Ctrl+N (new) | Review |
| Save / Save As | Ctrl+S / Ctrl+Shift+S | same | OK |
| Import | Ctrl+I | Ctrl+O (open file) | Review (Ctrl+I = Add Video Track upstream) |
| Export | Ctrl+M | Ctrl+E (Export Video) | Keep Ctrl+E — Ctrl+M mutes the selected track |

Rules: every changed default is listed here; conflicts are resolved in this file
before code changes; users can always rebind in the shortcut editor.

## Patti’studio additions

| Action | Key | Status |
|---|---|---|
| Show/hide left panels (Media) | Shift+F7 (F7 is the 360p preview scale) | Added (UI-002) |
| Show/hide right panels (Properties) to enlarge the preview | Shift+F8 (F8 is the 540p preview scale) | Added (UI-002) |
| Focus preview: hide or show both side panels | Shift+F9 | Added (UI-002) |
| Selection Tool | V | Added (TIMELINE-002) |
| Razor Tool: click a clip to cut it | C | Added (TIMELINE-002); plain C / V no longer copy / paste (Ctrl+C / Ctrl+V do) |
| Hand Tool: drag to scroll the timeline | H | Added (TIMELINE-002) |
| Zoom Tool: click to zoom in, Alt+click to zoom out | Z | Added (TIMELINE-002); Lift keeps Delete / Backspace |
| Track Select Forward Tool (Shift+click: one track) | — (Premiere uses A; A is Append here) | Added (TIMELINE-002); key pending owner decision |
| Ripple Edit Tool | — (Premiere uses B; B is Overwrite here) | Added (TIMELINE-003); key pending owner decision |
| Rolling Edit Tool | N | Added (TIMELINE-003) |
| Slip Tool | Y | Added (TIMELINE-003) |
| Slide Tool | U | Added (TIMELINE-003) |
