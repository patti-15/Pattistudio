# Export preset test — Linux dev container (2026-12-08)

- Command: `python3 tests/engine/test_export_presets.py` (MLT 7.43 dev at `/opt/mlt`, Ubuntu FFmpeg)
- Machine: cloud dev container, no GPU. **Not the reference PC.**

| Preset | Encoders present | Rendered | Result |
|---|---|---|---|
| h264-high (libx264 CRF 18, AAC 320k) | yes | yes | PASS: h264, 1920x1080, 60/1, AAC 48 kHz (2.9 MB for 2 s) |
| h264-nvenc (h264_nvenc CQ 19) | yes | **no** (no NVIDIA GPU) | SKIP |
| hevc-nvenc (hevc_nvenc CQ 21) | yes | **no** (no NVIDIA GPU) | SKIP |
| h264-draft (libx264 veryfast CRF 23) | yes | yes | PASS: h264, 1920x1080, 60/1, AAC 48 kHz (1.4 MB for 2 s) |

0 failures. NVENC presets still need a run with `--gpu` on the RTX 5060 PC (RENDER-001 acceptance).
The Windows CI run repeats this with the bundled `melt.exe` / `ffmpeg.exe`.
