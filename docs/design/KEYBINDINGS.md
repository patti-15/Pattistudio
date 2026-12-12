# Keybindings

Goal (DES-009.e): Premiere Pro–inspired defaults, fully configurable.
Upstream Shotcut already has a configurable shortcut editor
(*Settings → Keyboard Shortcuts*, `actionKeyboardShortcuts`). Patti’studio work is to
change **defaults**, not to build a new system (task UI-005).

“Current” = upstream Shotcut default verified in source (`app/src/docks/timelinedock.cpp`,
`app/src/mainwindow.cpp`, 2026-12-08). “Target” = Patti’studio default.

Owner decision 2026-12-09: **all defaults follow Premiere Pro (Windows)**. Source:
Adobe "Default keyboard shortcuts" (helpx.adobe.com, Premiere Pro). Keys for commands
Patti'studio does not have yet (Insert ",", Match Frame F, Rate Stretch R, Window
Shift+1..8, Render Enter) stay free or keep the Shotcut command where noted.

| Action | Premiere (Windows) | Patti'studio now | Note |
|---|---|---|---|
| New Project | Ctrl+Alt+N | Ctrl+Alt+N | was Ctrl+N |
| Open Project | Ctrl+O | Ctrl+O | Open File |
| Close Project | Ctrl+Shift+W | Ctrl+Shift+W | was Ctrl+W |
| Save / Save As / Save a Copy | Ctrl+S / Ctrl+Shift+S / Ctrl+Alt+S | same (Backup and Save) | OK |
| Import | Ctrl+I | Ctrl+I (Import Media) | Add Video Track lost Ctrl+I |
| Export Media | Ctrl+M | Ctrl+M | was Ctrl+E; Mute Track lost Ctrl+M |
| Exit | Ctrl+Q | Ctrl+Q | OK |
| Undo / Redo | Ctrl+Z / Ctrl+Shift+Z | Ctrl+Z / Ctrl+Shift+Z (Ctrl+Y too) | OK |
| Cut / Copy / Paste | Ctrl+X / C / V | same | OK |
| Paste Attributes | Ctrl+Alt+V | Ctrl+Alt+V | OK |
| Clear (lift) | Delete / Backspace | Delete / Backspace | OK |
| Ripple Delete | Shift+Delete | Shift+Delete, Shift+Backspace | X removed |
| Select All / Deselect All | Ctrl+A / Ctrl+Shift+A | Ctrl+A / Ctrl+Shift+A | was Ctrl+D; Media panel Select All lost Ctrl+Shift+A |
| Speed/Duration | Ctrl+R | Ctrl+R | Magnetic Timeline moved to Ctrl+Shift+R |
| Overwrite | . | . | was B; Nudge moved |
| Link / Unlink | Ctrl+L | Ctrl+L (Unlink Audio) | Lock Track lost Ctrl+L |
| Group / Ungroup | Ctrl+G / Ctrl+Shift+G | Ctrl+G, Ctrl+Shift+G (toggle) | OK |
| Add Edit / to All Tracks | Ctrl+K / Ctrl+Shift+K | same | S / Shift+S removed |
| Lift / Extract | ; / ' | ; / ' (Ripple Delete) | Toggle Keyframe moved to Ctrl+Alt+K |
| Snap | S | S | was Ctrl+P |
| Zoom In / Out / to Sequence | = / - / \\ | = (+) / - / \\ (0 too) | Player Loop lost \\ |
| Mark In / Out | I / O | I / O | OK |
| Ripple Trim Previous / Next Edit to Playhead | Q / W | Q / W | Shift+I / Shift+O removed |
| Add Marker | M | M | OK |
| Next / Previous Marker | Shift+M / Ctrl+Shift+M | Shift+M / Ctrl+Shift+M | was > / < |
| Clear Current Marker | Ctrl+Alt+M | Ctrl+Alt+M | Cycle Marker Color lost it |
| Go to Next / Previous Edit | Down / Up | Down / Up | was Alt+Right / Alt+Left; current-track Up/Down removed |
| Nudge clip 1 frame | Alt+Left / Alt+Right | Alt+Left / Alt+Right | was , / . |
| Select Next / Previous Clip | Ctrl+Down / Ctrl+Up | Ctrl+Down / Ctrl+Up | Select Clip Above/Below moved to Ctrl+Alt+Up/Down |
| Select Clip at Playhead | D | D (Ctrl+Space too) | OK |
| Play / Shuttle | Space / J K L | same | OK |
| Step / Home / End | Left Right / Home / End | same | OK |
| Maximize Frame | ` | ` (Focus Preview, Shift+F9 too) | OK |
| Tools | V A B N C Y U H Z | same | Rate Stretch (R), Pen (P), Type (T) not built yet |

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
| Track Select Forward Tool (Shift+click: one track) | A | Added (TIMELINE-002); A moved from Append (owner approved 2026-12-09) |
| Ripple Edit Tool | B | Added (TIMELINE-003); B moved from Overwrite |
| Rolling Edit Tool | N | Added (TIMELINE-003) |
| Slip Tool | Y | Added (TIMELINE-003) |
| Slide Tool | U | Added (TIMELINE-003) |
