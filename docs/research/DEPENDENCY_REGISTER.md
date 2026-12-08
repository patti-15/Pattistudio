# Dependency Register

Every external dependency: purpose, source, version, license, integration.
Windows versions are whatever MSYS2 UCRT64 ships at build time; exact versions are
recorded per CI run in the `test-results/versions.txt` artifact.

| Dependency | Purpose | Source | Version (pinned/observed) | License | Integration |
|---|---|---|---|---|---|
| Shotcut | Application base (UI, timeline, export) | https://github.com/mltframework/shotcut | `5364ad6b` (2026-12-05) | GPL-3.0-or-later | Vendored in `app/` via `git subtree --squash` |
| MLT | Multimedia engine | https://github.com/mltframework/mlt | MSYS2 7.42.0 (Windows); 7.43.0 dev `9b33b62a` (Linux experiments) | LGPL-2.1+ / GPL modules | MSYS2 package, shipped in portable folder |
| Qt 6 | UI toolkit | https://www.qt.io / MSYS2 | MSYS2 current (≥ 6.10 expected) | LGPL-3.0 / GPL | MSYS2 packages; DLLs + plugins bundled |
| FFmpeg | Decode/encode | https://ffmpeg.org / MSYS2 | MSYS2 current | LGPL-2.1+ / GPL (MSYS2 build enables GPL parts) | via MLT avformat; ffmpeg.exe bundled |
| FFTW | Audio analysis (waveforms, spectrum) | https://fftw.org | MSYS2 current | GPL-2.0+ | link |
| frei0r-plugins | Many video effects (shake, glow, RGB split…) | https://frei0r.dyne.org | MSYS2 current | GPL-2.0+ | `lib/frei0r-1` in portable folder |
| MSYS2 toolchain (GCC, CMake, Ninja) | Build | https://www.msys2.org | runner image | various (GPL w/ runtime exception) | CI only |
| msys2/setup-msys2 GitHub Action | CI | https://github.com/msys2/setup-msys2 | v2 | MIT | CI only |
| Python 3 | Engine tests | python.org | runner / MSYS2 | PSF | tests only |

Not yet integrated but used by upstream features (availability on Windows unverified):
LADSPA swh-plugins (audio filters), movit (GPU effects), OpenCV (motion tracker), whisper.cpp (speech-to-text),
Glaxnimate (Lottie/vector), rubberband (pitch), SDL2.

| ladspa-swh (ddennedy fork, branch `shotcut`) | built in Windows CI, shipped in `lib/ladspa` | GPL-2.0-or-later | audio filters: compressor, limiter, reverb, EQ, pass filters |
