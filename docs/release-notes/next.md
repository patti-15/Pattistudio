## What's new

- Studio: Neon Border, Electric Border, Energy Ring and the Electric / Neon Outlines work two ways. Drop one on a clip (or select the clip and click the card) and it becomes that clip's effect, drawn round the clip: round a logo's or character's edge, or round the edge of a video. Drop it beside the clips (or with no clip selected) and it is its own layer over the whole video. The clip effect is called Animated Frame in the clip's effects and can be removed there.

- Studio: a new **In & Out** chip in Effects gathers the clip entrance and exit animations (Zoom Blur In, Spin Blur In, Flash Zoom In, Zoom Punch In, Flash In, Spin In, Out Reveal, Blur In/Out, Flash In/Out, Fade In/Out). Before they were only under All effects.
- Studio: Energy Ring is redrawn: a white core flash, a glowing shock ring with a soft inner glow, a slower blue ring and sparks shooting out (it was a ring of soft dots).

## Fixes

- Studio: Opacity works on the bottom track: a clip at 43 % shows at 43 % over black in the player and in MP4 exports (before, anything above 0 % looked like 100 %). Projects saved earlier are fixed when they open; exports with transparency (PNG, ProRes 4444, WebM alpha) keep a transparent background.
- Studio: the update installs again instead of waiting forever for "other running programs: pattistudio.exe". That was Patti'studio's own startup watchdog (a hidden helper that restarts the editor if it crashes on startup); it is no longer counted. A copy left running in the background without a window is ended before the update installs, and a second open Patti'studio window is named as such, so you know which one to close.
- Studio: the logo animations now bring your logo. The first time, they ask for your logo file (the same logo Pattimage uses); a dark background round it is made transparent, and the logo goes on a track above the video at the playhead with the animation already on it. The My Logo card in the Logo chip changes the logo. A selected image clip still gets the animation itself.
- Studio: a cut transition is now one see-through box centred exactly on the cut, half over the end of the first clip and half over the start of the second (before, a small red button sat on the second clip only). Click the box to change the speed or remove it. Dissolve, Wipe and the other overlapping transitions are drawn see-through too.
- Studio: Light Sweep no longer shows the first clip again behind the band: the band of light widens into a white-out on the cut and the second clip comes out from under it.
- Studio: Mask Reveal opens the second clip over the first in a rounded box from the middle of the frame (before it went through a black screen).
- Studio: a new scoreboard (or stat card) comes with Size, Position & Rotate: drag it in the player to move it or resize it, or type the values in Effect Controls. Score changes and Edit keep the position.
- Studio: the Razor tool snaps to the edges of clips on other tracks, to markers and to the playhead when the cut line is close (the line turns yellow); hold Alt to cut anywhere. Trimming a clip snaps to the clips above and below in Ripple mode too, and a guide line shows where it snapped.
- Studio: titles in the Empatti, trailer, HUD and logo presets are bold again. Their font weight was written in an old format that the Qt 6 text engine reads as thin text.
- Studio: Equipment Reveal no longer shrinks the picture (black edges showed round it); Damage Zoom's damage number and Skill Spotlight's skill name are bigger, and Score Update, Skill Spotlight and Equipment Reveal put their text on a dark plate so it reads on any scene.
