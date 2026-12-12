# Effect performance notes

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
preview scaling changes them the same way. The user-facing Blur In / Blur Out
motion effects still use IIR blur (their panel shows its amount).

## Ideas not done yet

- Glow looks (Dreamy Glow, Neon Night, Golden Hour, Glow): `mask_start`
  (box_blur r = 23 x amount) + `mask_apply` (frei0r.screen) matches frei0r glow
  within 44 dB at +40 % speed, but shows as two mask filters in Effect Controls.
- Color looks are bound by the YUV to RGBA conversion of `lift_gamma_gain`;
  swapping saturat0r for colorchannelmixer or a LUT did not help.
