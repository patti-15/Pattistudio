# UI Design System (initial)

Scope: Patti’studio look on top of the Shotcut Qt Widgets + QML UI.
Status: **draft**. Nothing here is implemented yet except the app name.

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

## Tokens (proposal)
| Token | Value |
|---|---|
| Background | #121316 |
| Panel | #1A1C20 |
| Raised | #23262B |
| Border | #2E3238 |
| Text primary / secondary | #ECEEF1 / #9AA1AB |
| Accent (Patti’studio) | #7C5CFF |
| Video track | #3D7BFF |
| Audio track | #2FBF71 |
| Text/graphics track | #F2A93B |
| Effect track / blocks | #C04BFF |
| Danger | #FF5A5F |
| Radius | 6 px panels, 4 px controls |
| Font | Segoe UI Variable / Segoe UI (Windows system) |

## Icons
One consistent outline icon set with an open license (candidate: Lucide, ISC) to
replace the mixed upstream Oxygen icons, recorded in `LICENSE_REGISTER.md` before use.
