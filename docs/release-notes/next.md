## What's new

- Studio: Neon Border, Electric Border, Energy Ring and the Electric / Neon Outlines work two ways. Drop one on a clip (or select the clip and click the card) and it becomes that clip's effect, drawn round the clip: round a logo's or character's edge, or round the edge of a video. Drop it beside the clips (or with no clip selected) and it is its own layer over the whole video. The clip effect is called Animated Frame in the clip's effects and can be removed there.

## Fixes

- Studio: Opacity works on the bottom track: a clip at 43 % shows at 43 % over black in the player and in MP4 exports (before, anything above 0 % looked like 100 %). Projects saved earlier are fixed when they open; exports with transparency (PNG, ProRes 4444, WebM alpha) keep a transparent background.
- Studio: the update installs again instead of waiting forever for "other running programs: pattistudio.exe". That was Patti'studio's own startup watchdog (a hidden helper that restarts the editor if it crashes on startup); it is no longer counted. A copy left running in the background without a window is ended before the update installs, and a second open Patti'studio window is named as such, so you know which one to close.
- Studio: the logo animations now bring your logo. The first time, they ask for your logo file (the same logo Pattimage uses); a dark background round it is made transparent, and the logo goes on a track above the video at the playhead with the animation already on it. The My Logo card in the Logo chip changes the logo. A selected image clip still gets the animation itself.
