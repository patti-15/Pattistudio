# UI Design System (initial)

Scope: Patti’studio look on top of the Shotcut Qt Widgets + QML UI.
Status: **draft**. Implemented so far: app name, logo, color theme.

## Principles
Modern, minimal, premium, original. Low clutter. Professional controls are available
but simple controls come first. Never copy Premiere/CapCut branding, icons or assets.

## Workspace (DES-009.a)
Left: Media / Effects / Animations / Audio / Text libraries (tabbed).
Center: Preview monitor with on-canvas transform handles and guides.
Right: Properties (Inspector) with keyframe controls.
Bottom: multi-track timeline with the tool bar on its left edge; Export button top-right.
Implementation: a Patti’studio default dock layout replacing upstream “Editing” layout
(upstream supports saved layouts: `app/src/defaultlayouts.h`).

Current default (owner feedback 2026-12-08: "only show Keyframes/Markers when used, like Premiere";
"mix of Premiere Pro and CapCut, less crowded"): Media + Elements on the left, Properties + Effects on
the right, only the Timeline at the bottom. Keyframes, Markers, Export, Jobs, History, Files and the
audio meter keep a place but start hidden; Keyframes opens from the Effects panel button or a
parameter's keyframe toggle, Export from the Export button, Jobs when an export starts, the rest from
the View menu. Side panels collapse with Shift+F7 / Shift+F8 / Shift+F9 (focus preview).

Premiere layout (owner references 2026-12-09, layout version 6): the left column is one panel whose
pages are tabs on top (Media, Effect Controls, Properties, Stickers); panel tabs everywhere sit on
top, as in Premiere. Right column Source/Program monitor on top and the
Timeline below with the audio meter beside it. Effect Controls starts with quick buttons for Motion,
Opacity, Crop and Basic 3D. The Timeline panel is locked in place; right-click its title > Unlock
Panel (or View > Lock Timeline Panel) before dragging it elsewhere.

## Color theme (owner decision 2026-12-08: red, dark red, gray, dark gray, black)
Implemented as the default “dark” theme (`app/src/mainwindow.cpp` `changeTheme`, `app/src/resources/qtquickcontrols2-dark.conf`, timeline QML).

| Token | Value | Use |
|---|---|---|
| Black / base | #121214 | lists, text fields, timeline background |
| Dark gray / window | #1c1c1f | panels, window |
| Alternate | #19191c | alternating rows |
| Gray / button | #2a2a2e | buttons, selected tabs, tooltips |
| Light gray | #3a3a40 | borders, scroll handles |
| Text | #e6e6e9 (disabled #6a6a72) | |
| Red / highlight | #c8102e | selection, sliders, progress, menu hover |
| Bright red / accent | #e01f3d | active tab line, default button border |
| Dark red | #8a0f22 | hover on dark red elements, menubar |
| Link | #ff4d5e | |
| Video clip | #9e1b32 | timeline |
| Audio clip | #4b4b52 | timeline |
| Effect block (adjustment clip) | #d4475a | timeline |
| Transition | #6e6e78 | timeline |
| Selected track tint | rgba(224, 31, 61, 0.22) | timeline |
| Radius | 4 px tabs/controls | |
| Font | Windows system font (Segoe UI) | |

## Icons
One consistent outline icon set with an open license (candidate: Lucide, ISC) to
replace the mixed upstream Oxygen icons, recorded in `LICENSE_REGISTER.md` before use.

## Icons
Minimal 1.6 px line icons from Lucide (ISC), color `#d9d9de`, rendered to PNG (32 and 64 px) by
`scripts/icons/build_icons.py` from `scripts/icons/icon_map.txt`. Theme name `pattistudio`, falls back to the
upstream `dark` theme for unmapped names. To change an icon: edit the map, run the script, update `resources.qrc`.

## Layout version 7 (owner reference image, 2026-12-09)

Reference: `/mnt/project-files/design/reference-ui-2026-12-09.png` (owner-made mockup).
Icon rail on the left edge (`pattistudioPanelRail`, Lucide icons `pattistudio-rail-*`);
left dock group: Media (Project), Stickers, Files, Export, History, Jobs; right dock group:
Properties, Effect Controls; center: Source/Program monitor; bottom (both corners): Timeline +
audio meter. Next steps from the reference: workspace tabs in the title row, Properties with
Transform / Opacity / Audio / Speed / Color sections, thumbnail grid in Project, red timecode.

### Owner decision 2026-12-09: the reference image is the UI/UX reference

The owner accepted `/mnt/project-files/design/reference-ui-2026-12-09.png` as Patti'studio's UI/UX
design reference. Reach this look without losing existing features. Shared design language:

1. Panels stay resizable (dock splitters).
2. Panels can be dragged to other places (Qt docks; the Timeline panel starts locked and is
   unlocked from its title's right-click menu, as before).
3. Timeline: modern clip blocks (rounded, calm fill, thumbnail at the start, name on top) and
   clearly visible audio waveforms.
4. The selected tool and the active panel are marked in red (#e01f3d line / tint).
5. No unneeded borders and no old-style Windows controls (flat spin boxes, flat tables,
   section headers instead of group boxes).

Areas: top bar with workspaces (Editing, Color, Effects, Audio, Graphics) and Export; left:
project files, media, effects, transitions, titles (icon rail); center: large monitor without a
frame; right: Transform, effects, color and audio properties; bottom: multi-track timeline.
Colors: anthracite, dark gray, light gray, red and burgundy (palette above). Brand: the
Patti'studio logo with red accent lines (the mockup spells it "Patti'sstudio"; the product name
stays Patti'studio).

### Owner decision 2026-12-09: Home / Project Launcher and Export references

- Home: `/mnt/project-files/design/reference-home-2026-12-09.png` is the start screen reference
  (UI-006). Same palette, icons and design system as the editor; no slow intro animations.
- Export: the owner finds the current export panel too busy and wants a simple dialog laid out
  like the CapCut export window in the owner's screenshots (`reference-export-1/2`). Only the
  layout idea is used; no CapCut names, icons or other assets (UI-007).
