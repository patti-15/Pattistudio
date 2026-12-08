# Effect Catalog

Target (DES-027): 25–50 useful effects with 2–5 controls each, in 10 categories.
Strategy: **adapt existing upstream filters first** (each is an MLT service plus a
QML UI in `app/src/qml/filters/<name>/`), then add Patti’studio presets with
simplified controls. Only write new MLT filters for real gaps.

Status keys: **UPSTREAM** = exists in Shotcut source (UI + MLT service) ·
**PRESET** = needs a Patti’studio preset/simplified UI on top of upstream ·
**NEW** = custom implementation needed · Availability in our Windows build is
confirmed only after the CI service inventory (`artifacts/mlt-filters.txt`).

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
