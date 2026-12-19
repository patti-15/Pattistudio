# Effect Catalog

Target (DES-027): 25–50 useful effects with 2–5 controls each, in 10 categories.
Strategy: **adapt existing upstream filters first** (each is an MLT service plus a
QML UI in `app/src/qml/filters/<name>/`), then add Patti’studio presets with
simplified controls. Only write new MLT filters for real gaps.

Status keys: **UPSTREAM** = exists in Shotcut source (UI + MLT service) ·
**PRESET** = needs a Patti’studio preset/simplified UI on top of upstream ·
**NEW** = custom implementation needed · Availability in our Windows build is
confirmed only after the CI service inventory (`artifacts/mlt-filters.txt`).

## Patti’studio one-click presets (FX-001)

Stock filter sets in `app/filter-sets/` (installed to `share/shotcut/filter-sets`). They appear in the
Filters panel under their name; applying one adds the upstream filter with tuned values, and the
upstream UI then offers its controls for fine-tuning. Verified by `tests/engine/test_effect_presets.py`
(service present + visible change vs. unfiltered render).

| Preset | Service | Values | Linux dev check | Windows CI |
|---|---|---|---|---|
| Patti'studio Camera Shake | `frei0r.camerashake` | amp X/Y 0.04 (≈20 px), rotation 0.01, zoom 0.02, speed 0.12 | SKIP (frei0r too old) | PASS |
| Patti'studio RGB Split | `frei0r.rgbsplit0r` | vertical 0.5 (none), horizontal 0.55 (≈12 px at 1080p) | PASS | PASS |
| Patti'studio Glitch | `frei0r.glitch0r` | frequency 0.3, block 0.4, shift 0.3, color 0.3 | PASS | PASS |
| Patti'studio Glow | `frei0r.glow` | blur 0.3 | PASS | PASS |
| Patti'studio Vignette | `vignette` | radius 0.5, feather 1.2, opacity 0.25, cosine | PASS | PASS |
| Patti'studio Zoom Punch In | `affine` | 120% → 100% over 0.4 s (smooth) at clip start | PASS (settles by frame 50) | pending |
| Patti'studio Title Center | `dynamictext` | 120 px bold white, dark outline, centered | PASS | pending |
| Patti'studio Lower Third | `dynamictext` | white on brand red bar, bottom left | PASS | pending |
| Patti'studio Caption | `dynamictext` | white on 60% black, bottom center | PASS | pending |
| Patti'studio Flash In | `brightness` | level 2 → 1 over 0.25 s at clip start | PASS (settles by frame 50) | pending |

## Voice presets (AUDIO-010)

Audio filter sets in `app/filter-sets/`, built from upstream filters that have a Patti'studio UI, so
every value stays editable. Checked by `tests/engine/test_audio.py` on pink noise (band energy below
120 Hz, around 1 kHz and above 7 kHz vs. the unfiltered render) and, for Robot, on a 440 Hz tone.

| Preset | Filters | Values | Pass condition |
|---|---|---|---|
| Patti'studio Voice Radio | High Pass + Low Pass | 300 Hz / 4.5 kHz, rolloff 2 | low and high −10 dB, middle within 6 dB |
| Patti'studio Voice Telephone | High Pass + Low Pass | 400 Hz / 3 kHz, rolloff 4 | same as Radio |
| Patti'studio Voice Underwater | Reverb, then Low Pass | reverb room 6, time 15 s; 350 Hz rolloff 4 (after the reverb, so the echo is muffled too) | high −30 dB; middle at least 10 dB lower than the lows, relative to the dry noise (the reverb adds level) |
| Patti'studio Voice Robot | Pitch + Delay | −0.25 octave; 12 ms delay, −3 dB feedback, 50% wet | 10 dB less at 440 Hz |

## Transitions (FX-002)

Timeline transitions are made by overlapping clips; the Properties panel then offers Dissolve, Cut
and 24 stock wipes (`widgets/lumamixtransition.*`, MLT `luma` + `mix`). Checked by
`tests/engine/test_transitions.py` (middle frame of a red→blue transition):

| Transition | Panel name | MLT | Linux dev check | Windows CI |
|---|---|---|---|---|
| Dissolve | Dissolve | `luma` (no resource) | PASS (blend 121,0,122) | PASS |
| Wipe left/right | Bar Horizontal | `luma` `%luma01.pgm` | PASS | PASS |
| Wipe top/bottom | Bar Vertical | `luma` `%luma02.pgm` | PASS | PASS |
| Iris | Iris Circle | `luma` `%luma19.pgm` | PASS | PASS |
| Zoom | — | not in upstream transition panel; use the **Patti'studio Zoom Punch In** effect on the incoming clip | covered by effect preset | — |
| Flash | — | not in upstream transition panel; use the **Patti'studio Flash In** effect on the incoming clip | covered by effect preset | — |

## Priority effects (owner list)

| Effect | Category | Upstream basis (filter dir → MLT service) | Status | Notes |
|---|---|---|---|---|
| Camera Shake | Camera | `shake` → `frei0r.camerashake` | UPSTREAM | needs frei0r on Windows |
| Smooth Zoom | Camera | `size_position` (affine) keyframes + easing | PRESET | animation preset |
| Impact Zoom | Camera | affine keyframes, short ease-out + `blur` | PRESET | |
| RGB Split | Distortion | `rgbsplit0r` → frei0r | UPSTREAM | |
| Glitch | Distortion | `glitch` (frei0r glitch0r) | UPSTREAM | |
| Glow | Lighting | `glow` (frei0r / movit variants) | UPSTREAM | |
| Flash | Lighting | `fadein_brightness`-style brightness keyframes / `strobe` | PRESET | |
| Gaussian Blur | Blur | `blur_gaussian` (avfilter) | UPSTREAM | |
| Radial Blur | Blur | none found | NEW | candidate: avfilter or custom |
| Motion Blur | Blur | `trails` (avfilter.tmix) approximates | PRESET / NEW | true transform motion blur is NEW |
| Directional Blur | Blur | `blur` variants | VERIFY | |
| Vignette | Color | `vignette` | UPSTREAM | |
| Film Grain | Retro | `grain` / `noise_fast` | UPSTREAM | |
| VHS | Retro | `oldfilm` + `scanlines` + `rgbsplit0r` | PRESET | combo preset |
| Pixelate | Image | `mosaic` | UPSTREAM | also privacy tool |
| Spotlight | Lighting | `mask_alphaspot` + brightness | PRESET | gaming highlight |
| Mirror | Image | `mirror` | UPSTREAM | |
| Focus Blur | Blur | `mask_alphaspot` (invert) + blur | PRESET | |

## Other upstream filters useful for the catalog

Distortion: `distort`, `wave`, `fisheye`, `elastic_scale`, `vertigo`, `nervous`.
Color: `color`, `levels`, `lut3d`, `saturation`, `gradientmap`, `sepia`, `invert`, `posterize`, `threshold`, `halftone`.
Atmosphere/visualizers: `lightshow`, `dance`, `spectrum`, `waveform`, `audiolevelgraph`.
Image: `crop_*`, `dropshadow`, `outline`, `corners`, `reframe`, `size_position`.
Keying/masks: `mask_chromakey`, `bluescreen0r`, `spillsuppress`, `chromahold`, `mask_shape`, `mask_alphaspot`, `blend_mode`.
Text: `dynamictext`, `richtext`, `typewriter`, `subtitle`. Gaming: `timer`, `tracker`.

## Gaps (NEW work)

Particles category (no upstream particle system), Radial Blur, true Motion Blur,
Impact/Smooth Zoom presets, Gaming category presets. Particles: evaluate Lottie
overlays (Glaxnimate) or a small MLT particle filter.

Catalog decisions are recorded per effect when implemented (FX tasks).
