## What's new

- **Faster effects:** zoom and shake effects (Critical Hit, Crit Pop, Impact Shake, Zoom Punch In, the Zoom / Shake motion effects and the zoom, whip, slide, glitch and impact cut transitions) now cost nothing on the frames where the picture is not moving. Measured on one CPU core at 1080p, these presets render 2.5 to 5 times faster.
- **Effects only where they act:** cut transitions and one-click intro / hit presets now cover only the frames they change, so the rest of the clip plays and exports at full speed (before, a blur or glow at rest slowed down the whole clip).
- **Blur effects about 6 to 9 times faster:** Zoom Blur In, Spin Blur In, Shake Blur Hit and the zoom, spin, whip, slide and blur cut transitions now use the Gaussian blur, which looks the same and renders much faster while the blur is on (Spin Blur In 5 → 41 fps, Zoom Blur In 8 → 72 fps on one core at 1080p).

## Fixes
- Trying an effect no longer takes back a real edit (a cut, a move) made within 2 seconds of starting the try when you press Remove.
- Impact Cut and Shake cut transitions, the Impact motion effect and Shake Blur Hit no longer leave the clip zoomed in by 6-14 % after the shake.
- The Pixelate cut transition no longer leaves small blocks on both clips for their whole length.
- Cinematic Impact no longer brightens the whole clip after the hit: the glow is on the hit only.
- The strong Blur cut transition no longer breaks into colored streaks at its peak.
