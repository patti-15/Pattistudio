# Effect performance notes

## FX-007 Static highlight masks, Windows 2026-12-14

The [frei0r 3.9.0 alphaspot setter](https://github.com/dyne/frei0r/blob/v3.9.0/src/filter/alpha0ps/alpha0ps_alphaspot.c)
compares incoming doubles to stored floats. Passing 0.22 again can trigger a
complete redraw every frame. Store the exact float value for static height
and feathering. Preserve interpolation precision for animated rectangles.

Windows melt 7.42, 1080p60, 180 frames, one render thread. Each optimized
run was bracketed by two original runs. The saved column uses the XML consumer
to serialize and reload the optimized project.

| Preset | Original FPS | Optimized FPS | Saved FPS |
| --- | --- | --- | --- |
| Player Highlight | 22.1, 21.9 | 47.4 | 47.0 |
| Skill Highlight | 18.8, 19.0 | 35.0 | 33.8 |

Run `python tests/engine/test_highlight_masks.py` with melt and ffmpeg on PATH.
Each preset produced identical RGB output over 12 frames per resolution
(854x480 and 1920x1080), both immediately and after an XML round trip.
For throughput use `python tests/engine/bench_effects.py --frames 180 --only Highlight`.

## FX-006 Windows measurements, 2026-12-13

Bundled melt 7.42, synthetic 1080p60 media. These measure engine throughput.
Interactive playback in the complete editor still needs a separate check.

- 66 filter sets and the baseline finished with exit code 0. The single-thread
  90-frame sweep measured 97.6 fps unfiltered, 17.5 for Skill Highlight,
  19.1 for Player Highlight and 19.8 for VHS Retro. The two highlights both
  use mask_start, frei0r.alphaspot and mask_apply. Profile the mask and
  compositing stages separately before replacing them.
- Blur In, 180 frames with a 30-frame ramp at 50 percent, one render thread.
  The legacy IIR runs took 9.25 and 8.86 seconds. Gaussian took 2.33 and
  2.55 seconds in the same alternating comparison. The two kernels have
  slightly different falloff. Editing saved IIR filters retains the old keys.
- The 60-second project took 40.0 seconds with libx264 fast CRF 23 (8 render
  threads) and 34.2 seconds with RTX 5060 H.264 NVENC CQ 19 (11 threads).
  ffprobe verified 3,600 video frames at 60 fps and AAC. These presets have
  different rate controls. This comparison does not measure quality parity.
  Rendering to a null sink took 34.0 seconds with 11 threads and 33.6
  seconds with 8. Increasing the thread limit did not help on this project.
  Frame processing and layer compositing are the next targets for profiling.
- Qt offscreen check with 95 move events in one burst observed three position
  changes including the initial click and the final release at frame 150.
  No stale timer seek followed the release.

Run with the portable bin directory on PATH. The two optional Qt checks use
PySide6-Essentials 6.12.1. Only pass --nvenc on a supported NVIDIA machine.

```sh
python tests/engine/bench_effects.py --frames 90
python tests/engine/bench_effects.py --frames 180 --motion-blur-pair
python tests/engine/test_motion_presets.py
python tests/engine/check_motion_panel.py
python tests/engine/check_scrubbing.py
python tests/engine/stress_export.py --nvenc
```

Measured 2026-12-12 with `tests/engine/bench_effects.py` (melt 7.22, Linux
container, one render thread, 1080p60 test clip, 120 frames). Absolute numbers
depend on the machine; compare effects with each other and with "(none)".
On Linux run it under `xvfb-run -a`: qtblend / qtcrop / mask filters need a
display there, otherwise they fail silently and look free.

## What costs what (1080p, one thread)

| Filter | at rest | active |
|---|---|---|
| no filter | ~180 fps | |
| `brightness`, `box_blur` | ~140 fps (skip at rest) | box r=10 ~33 fps |
| `qtblend` (rect) | ~137 fps (skip at rest) | ~27-30 fps |
| `affine` | **~22 fps** (redraws every frame) | ~17 fps |
| `frei0r.IIRblur` | ~50 fps | 2-10 fps, and **streaks from 0.85** |
| `avfilter.gblur` | identity at sigma 0 | ~62 fps at any sigma |
| `frei0r.glow` | ~33 fps, and **0 still brightens** | ~17 fps |
| `frei0r.saturat0r` | ~37 fps | |
| `frei0r.rgbsplit0r` | ~37 fps | |
| `frei0r.pixeliz0r` | 0.002 is **not** untouched (2-4 px blocks) | |
| `lift_gamma_gain` | ~50 fps (mostly the YUV to RGBA conversion) | |
| `avfilter.dblur` | ~29 fps | |
| `dynamictext` / `qtext` | ~46-52 fps | |
| `qtcrop` (Letterbox) | ~40 fps | |

Rules that follow:

1. Native MLT filters (`brightness`, `box_blur`, `qtblend`) skip work at their
   rest value; frei0r and avfilter filters never do. A keyframed frei0r or
   avfilter effect must not cover frames where it does nothing.
2. Zoom / shake without rotation: `qtblend`, never `affine`. qtblend needs the
   opacity in the rect (`x% y% w% h% 1`); without it it draws nothing.
   qtblend rotates around another origin than affine, so rotations stay on
   affine (limited to their keys).
3. Rest values must be the untouched picture (pixeliz0r 0, not 0.002; glow is
   never untouched, so a keyed glow must be limited to its keys).

## How the app applies rule 1

- Cut transitions: `limitToActiveRange()` in `timelinedock.cpp` gives each
  filter in/out points around its keys (keys moved to count from the new in).
- One-click presets: `scripts/elements/mark_active_ranges.py` writes
  `pattistudio:active = "first last"` (seconds) on filters that are untouched
  outside their keys; `AttachedFiltersModel::add()` limits them (after the
  combo shift). Both store the range relative to the clip in
  `_shotcut:filter_in` / `_shotcut:filter_out`, as pasted filters do.
- Tests: `test_fast_motion.py` (qtblend looks like affine),
  `test_active_ranges.py` (limited presets render the same frames),
  `test_cut_transitions.py` (frame after the effect is untouched).

## Results (frames per second, as the app applies the preset, 2 s clip)

| Preset | before | after |
|---|---|---|
| Zoom Punch In | 18 | 91 |
| Crit Pop | 20 | 107 |
| Impact Shake | 19 | 77 |
| Flash Zoom In | 18 | 74 |
| Critical Hit | 12 | 54 |
| Impact Frame | 36 | 114 |
| Whip Blur Hit | 7.5 | 42 |
| Cinematic Impact | 7.0 | 19 |
| Spin Blur In / Zoom Blur In | 4.7 / 6.4 | 41 / 72 (with the Gaussian blur) |
| Shake Blur Hit | 6.8 | 42 |

On a longer clip the "after" numbers approach the unfiltered speed, because
the effect frames are a smaller share of it.

## IIR blur -> Gaussian blur

Presets and cut transitions that animated `frei0r.IIRblur` now animate
`avfilter.gblur` (panel "Blur: Gaussian", `blur_gaussian_av`) with one key
per frame: sigma = `iirSigma(amount)` (table in `make_looks.py` and
`timelinedock.cpp`), fitted with melt on a test chart and an edge profile
(30-46 dB per frame against the IIR presets). Both blurs are in pixels, so
preview scaling changes them the same way. FX-006 extends this approach to
new Blur In / Blur Out effects. Saved IIR effects keep their original service.

## Text cards and static bars (2026-12-12, evening)

`bench_effects.py`, 1080p, one core, this container:

| Preset | Before | After | Change |
| --- | --- | --- | --- |
| Kill Card, 10 s clip | 53 fps | 142 fps | Text limited to its seconds |
| Round Start, 10 s clip | ~45 fps | 123 fps | Same |
| Letterbox 2.39 | 42 fps | 76 fps | Bars are two `avfilter.drawbox` fills (YUV) instead of `qtcrop` (RGBA) |
| Cinematic Film | 17.6 fps | 23.5 fps | Same |

- qtext (Text: Simple, used by every text card) ignores the fifth geometry
  value (MLT 7.22 to 7.42) that the text presets used to fade in and out. The
  cards never faded and stayed on screen for the whole clip, and qtext took
  every frame through RGBA. `mark_active_ranges.py` now writes those keys as
  the `opacity` property, which qtext reads and skips at 0 (the Text: Simple
  panel shows it as Opacity). It also limits the card to its keys.
- Static bars are filled boxes sized from the frame height (`make_looks.bars()`).
  The animated Cinematic Bars effect keeps `qtcrop`, because its keys are in
  pixels.
- Tried and not done:
  - Saturation through `avfilter.hue` before the grade.
  - YUV filters first in a look.
  - `avfilter.rgbashift` for the VHS colour split. It matches exactly
    (rh -4, bh 4) but is not faster.
  - All of these gave no gain or changed the look (3-11 mean diff).

## Ideas not done yet

- Glow looks (Dreamy Glow, Neon Night, Golden Hour, Glow): `mask_start`
  (box_blur r = 23 x amount) + `mask_apply` (frei0r.screen) matches frei0r glow
  within 44 dB at +40 % speed, but shows as two mask filters in Effect Controls.
- Color looks are bound by the YUV to RGBA conversion of `lift_gamma_gain`;
  swapping saturat0r for colorchannelmixer or a LUT did not help.
