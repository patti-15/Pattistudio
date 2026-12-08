# Build Guide

## Windows (supported)
1. Install MSYS2 (https://www.msys2.org) and open **MSYS2 UCRT64**.
2. Install dependencies:
   ```bash
   pacman -Syu
   pacman -S --needed git mingw-w64-ucrt-x86_64-{cc,cmake,ninja,pkgconf,python,mlt,ffmpeg,fftw,frei0r-plugins} \
     mingw-w64-ucrt-x86_64-qt6-{base,declarative,multimedia,charts,websockets,5compat,svg,imageformats,tools,translations}
   ```
3. Configure, build, test, install:
   ```bash
   cmake -S app -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$PWD/install \
     -DWINDOWS_DEPLOY=OFF -DSHOTCUT_BUILD_TESTS=ON -DCLANG_FORMAT=OFF
   cmake --build build
   QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
   cmake --install build
   ```
4. Package the portable folder: `scripts/windows/package-msys2.sh install dist/Pattistudio`
5. Run `dist/Pattistudio/Pattistudio.cmd`.

CI does exactly this: `.github/workflows/windows-build.yml`. Package versions per run are in the
`test-results` artifact (`versions.txt`).

CI uses ccache (restored from the previous run with `actions/cache`). Measured 2026-12-08: the
`Build` step took 11 min 36 s without a cache and 3 min 11 s with a warm cache. The version
string (`SHOTCUT_VERSION`) is only defined on `main.cpp`, `mltcontroller.cpp` and
`mltxmlchecker.cpp`, so a new run number does not invalidate the cache for every file.

## Linux (development only)
Requires Qt ≥ 6.8 (Shotcut uses `QAbstractVideoBuffer`), MLT ≥ 7.36 (≥ 7.41 for Adjustment Clips),
FFTW, FFmpeg dev packages. Ubuntu 24.04's Qt 6.4 is too old.
MLT from source (verified 2026-12-08, 32 s on 4 cores):
```bash
cmake -S mlt -B mlt/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/mlt \
  -DUSE_VST2=OFF -DMOD_MOVIT=OFF -DMOD_PLACEBO=OFF -DMOD_DECKLINK=OFF -DMOD_RNNOISE=OFF \
  -DMOD_OPENFX=OFF -DMOD_XINE=OFF -DMOD_OPENCV=ON -DCLANG_FORMAT=OFF
cmake --build mlt/build && sudo cmake --install mlt/build
```
Headless runs of Qt-based MLT services need `xvfb-run -a`.

## Engine test
```bash
python3 tests/engine/test_render_pipeline.py --melt <melt> [--ffmpeg ffmpeg --ffprobe ffprobe] [--workdir DIR]
```
