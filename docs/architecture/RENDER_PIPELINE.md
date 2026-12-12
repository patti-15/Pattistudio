# Render Pipeline

## Preview (upstream)
Producer graph → MLT consumer (`rtaudio`/`sdl2_audio` + Qt video widget; D3D11 on Windows) with
`real_time` frame dropping. Preview scaling (Settings → Preview Scaling) renders at reduced size;
proxies substitute media during editing only.

## Export (upstream)
Encode dock writes an MLT XML snapshot and runs `melt` as a background job with an `avformat`
consumer. Editing remains possible upstream during export; DES-103.f requires **disabling editing
during final render** (task RENDER-003).

## Verified (Linux, MLT 7.43 dev, 2026-12-08)
- 1080p60 H.264/AAC MP4, exact frame count (570 = 300 + 300 − 30), A/V duration delta 14 ms,
  mixed 720p30 source conformed, transparent PNG composited, text rendered, sources unchanged.
  See `docs/testing/results/2026-12-08_engine_baseline.md`.

## To verify on Windows (CI + owner PC)
Each export target separately: MP4/H.264, MP4/H.265, AV1, MOV, WebM, MOV with alpha (ProRes 4444 or
QTRLE), GIF, MP3, WAV, PNG sequence; NVENC H.264/H.265/AV1 on the RTX 5060; cancellation; progress/ETA.

## Render screen (DES-103.g)
Upstream Jobs dock shows percent and elapsed/remaining estimate. Render FPS, processed frames, CPU/GPU
usage need to be added from real measurements (no fabricated values) — task RENDER-004.
