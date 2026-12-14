# Dependency Register

Every external dependency: purpose, source, version, license, integration.
Windows versions are whatever MSYS2 UCRT64 ships at build time; exact versions are
recorded per CI run in the `test-results/versions.txt` artifact.

| Dependency | Purpose | Source | Version (pinned/observed) | License | Integration |
|---|---|---|---|---|---|
| CPython | Desktop runtime | [Python](https://www.python.org/) | 3.12.14 | PSF | Preview only |
| PySide6 Essentials and Shiboken | Windows UI, fonts, compositing | [Qt](https://www.qt.io/development/open-source-lgpl-obligations) | 6.12.1 | LGPL/GPL/commercial by module | Dynamic libraries |
| Pillow | Image files and transforms | [Pillow](https://pillow.readthedocs.io/en/stable/about.html) | 13.0.0 | MIT-CMU | Wheel |
| NumPy | Mask arrays | [NumPy](https://numpy.org/doc/stable/license.html) | 2.3.5 | BSD-3-Clause | Wheel |
| opencv-python-headless | Morphology, contours and flood fill | [OpenCV](https://opencv.org/license/) | 5.1.0.95 | Apache-2.0 core, wheel notices | Wheel |
| PyInstaller | Local build | [PyInstaller](https://pyinstaller.org/en/stable/license.html) | 6.22.3 | GPL with bootloader exception | Build only and bootloader |
| Shotcut | Application base (UI, timeline, export) | https://github.com/mltframework/shotcut | `5364ad6b` (2026-12-05) | GPL-3.0-or-later | Vendored in `app/` via `git subtree --squash` |
| MLT | Multimedia engine | https://github.com/mltframework/mlt | MSYS2 7.42.0 (Windows); 7.43.0 dev `9b33b62a` (Linux experiments) | LGPL-2.1+ / GPL modules | MSYS2 package, shipped in portable folder |
| Qt 6 | UI toolkit | https://www.qt.io / MSYS2 | MSYS2 current (≥ 6.10 expected) | LGPL-3.0 / GPL | MSYS2 packages; DLLs + plugins bundled |
| FFmpeg | Decode/encode | https://ffmpeg.org / MSYS2 | MSYS2 current | LGPL-2.1+ / GPL (MSYS2 build enables GPL parts) | via MLT avformat; ffmpeg.exe bundled |
| FFTW | Audio analysis (waveforms, spectrum) | https://fftw.org | MSYS2 current | GPL-2.0+ | link |
| frei0r-plugins | Many video effects (shake, glow, RGB split…) | https://frei0r.dyne.org | MSYS2 current | GPL-2.0+ | `lib/frei0r-1` in portable folder |
| MSYS2 toolchain (GCC, CMake, Ninja) | Build | https://www.msys2.org | runner image | various (GPL w/ runtime exception) | CI only |
| msys2/setup-msys2 GitHub Action | CI | https://github.com/msys2/setup-msys2 | v2 | MIT | CI only |
| Python 3 | Engine tests | python.org | runner / MSYS2 | PSF | tests only |
| ladspa-swh | Audio filters (compressor, limiter, reverb, EQ, pass filters) | https://github.com/ddennedy/ladspa-swh | branch `shotcut` (same as upstream Windows build) | GPL-2.0-or-later | Built in Windows CI, shipped in `lib/ladspa` |
| Lucide icons | Minimal UI icons | https://github.com/lucide-icons/lucide | main (2026-12-08) | ISC | SVGs in `assets/icons/lucide`, PNGs in `app/icons/pattistudio` |

Not yet integrated but used by upstream features (availability on Windows unverified):
movit (GPU effects), OpenCV (motion tracker), whisper.cpp (speech-to-text),
Glaxnimate (Lottie/vector), rubberband (pitch), SDL2.
