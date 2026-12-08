# Animation Catalog

Target (DES-037): 10 entrance, 10 exit, 10 loop, 5 combination (35) + separate
text animations. Parameters: duration, speed, intensity, direction.

## Implementation basis

Upstream Shotcut supports keyframes on many filter parameters (Keyframes dock)
including `size_position` (affine: position, size, rotation) and opacity.
Animations will be **presets that write keyframes** into these filters, so the
result stays editable as normal keyframes (no hidden engine). Upstream also has
easing types on keyframes (linear, smooth, and a set of ease curves since 2023);
the exact list must be verified in `app/src/qml` before ANIM-001.

## Planned list (names are proposals until implemented)

| Type | Animations |
|---|---|
| Entrance (10) | Fade In, Slide In (L/R/T/B via direction), Zoom In, Zoom Out In, Pop, Spin In, Drop In, Blur In, Wipe In, Bounce In |
| Exit (10) | Fade Out, Slide Out, Zoom Out, Zoom In Out, Shrink, Spin Out, Fall Out, Blur Out, Wipe Out, Bounce Out |
| Loop (10) | Pulse, Breathe, Wiggle, Shake, Float, Rotate, Swing, Flicker, Heartbeat, Orbit |
| Combination (5) | Pop + Pulse, Slide + Shake, Zoom + Blur, Spin + Fade, Bounce + Float |

Text animations (separate): Typewriter (upstream `typewriter`), Fade Words, Slide Up, Pop Text, Glitch Text.

Utilities required: Reverse, Ping Pong, Mirror, Loop Count, Delay, Hold, Reset,
Copy Keyframes, Scale Keyframes. Randomization: start, speed, direction, size, rotation.
