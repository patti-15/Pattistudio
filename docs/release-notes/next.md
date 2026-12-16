## What's new


## Fixes

- Studio: Opacity works on the bottom track: a clip at 43 % shows at 43 % over black in the player and in MP4 exports (before, anything above 0 % looked like 100 %). Projects saved earlier are fixed when they open; exports with transparency (PNG, ProRes 4444, WebM alpha) keep a transparent background.
- Studio: the update installs again instead of waiting forever for "other running programs: pattistudio.exe". That was Patti'studio's own startup watchdog (a hidden helper that restarts the editor if it crashes on startup); it is no longer counted. A copy left running in the background without a window is ended before the update installs, and a second open Patti'studio window is named as such, so you know which one to close.

