# Windows CI — run for commit 4199bca (2026-12-08)

Machine: GitHub Actions `windows-latest`, no GPU. **Not the reference PC.**

| Check | Result |
|---|---|
| Build + unit tests | PASS, 9/9 |
| Engine render test | 8/8 PASS |
| Export presets | CPU presets PASS; NVENC encoders present, render SKIP (no GPU) |
| Effect presets (10) | 10/10 PASS incl. Camera Shake (frei0r 3.7.1), titles; Zoom Punch In / Flash In settle by frame 50 |
| Transitions | dissolve, wipe L/R, wipe T/B, iris PASS |
| Export formats (10) | H.264, H.265, AV1 (SVT), ProRes, VP9/Opus WebM, ProRes 4444 (yuva444p12le), GIF, MP3, WAV, PNG sequence: all PASS |
| Audio | volume −6 dB (6.00), fades, normalize −14.0 LUFS, Peak Limiter −6.00 dBTP: PASS |
| swh LADSPA build | FAILED (perl List::MoreUtils missing) → fixed in 49569e9, pending |
| Smoke launch + screenshot | PASS (demo project open, minimal icons) |

Not run: manual acceptance steps, NVENC on RTX 5060, GUI interaction (applying presets by hand).
