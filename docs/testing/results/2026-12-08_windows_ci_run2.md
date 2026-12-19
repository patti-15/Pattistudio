# Windows CI — run 48074205172 (commit f34ba5d, 2026-12-08)

Machine: GitHub Actions `windows` runner (no GPU). **Not the reference PC.**

| Check | Result |
|---|---|
| Build (MSYS2 UCRT64) | PASS |
| Upstream + Patti’studio unit tests (ctest) | 9/9 PASS, incl. `credentialstore` against real Windows Credential Manager |
| Engine render test | 8/8 PASS (A/V delta 15 ms) |
| Export presets | h264-high, h264-draft rendered PASS; NVENC encoders present, render SKIP (no GPU) |
| Effect presets | 5/5 PASS (Camera Shake 16.85, Glitch 76.87, Glow 12.10, RGB Split 6.27, Vignette 9.96 mean diff) |
| Smoke launch (20 s offscreen) | PASS |
| UI screenshot | Red/black theme and new layout visible. Bug found: Properties tab and audio meter missing on the right; fixed in `aba0c12`, to be re-checked in the next run |

Not run: manual acceptance steps, NVENC render on RTX 5060, registry check after saving an AI key.
