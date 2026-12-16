## What's new

- Faster overlays: Smoke, Light Leak, Confetti, Explosion, Fire, Bokeh Lights, Neon Border and Electric Border are drawn on a smaller canvas and scaled up, so they cost far less in the preview and the export (Smoke went from about 95 to 17 ms a frame at 1080p, Light Leak from 29 to 9, Neon Border from 26 to 11). They look the same on the timeline.
- Smoke uses fewer, denser puffs with one grey each, which halves its layers.
- Electric Border and Neon Border have far fewer layers: each lightning bolt is one smooth line (no more gaps at its bends) and the soft glow round the edge is a few stacked strokes instead of over a hundred blobs. Frames drawn round a clip with these styles get faster too.
- Name Tag slides in from the left and out to the right, with larger text.


## Fixes
