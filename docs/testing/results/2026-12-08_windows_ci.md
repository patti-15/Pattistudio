# Windows CI — 2026-12-08

Run: GitHub Actions “Windows build” run 48065684554 (pull_request, head `40eb0d3`), windows-latest, MSYS2 UCRT64.
Toolchain: GCC 16.2.0, CMake 4.5.1, Qt 6.12.1, MLT 7.42.0, FFmpeg 9.1, frei0r-plugins 3.7.1.

| Step | Result |
|---|---|
| Configure + build (`app/`) | PASS |
| Upstream unit tests (ctest, 8 tests) | PASS 8/8 |
| Portable package (`scripts/windows/package-msys2.sh`) | PASS (~414 MB unpacked, artifact zip 182 MB) |
| MLT inventory (bundled `melt.exe`) | 582 filter lines; 111 frei0r, 2 LADSPA, 0 movit |
| Engine render test (bundled `melt.exe`) | PASS 8/8 (570 frames, 1920×1080, 60/1, A/V delta 15 ms, PNG alpha, sources unchanged) |
| Launch smoke test (`pattistudio.exe`, offscreen, 20 s) | PASS |

History: run 48058228656 — 2 unit tests failed (MLT module path for test executables, CuteLogger DLL not on PATH);
run 48061692016 — smoke test exit 127 (libCuteLogger.dll not packaged). Both fixed.

Not covered by CI: real GPU, NVENC, hardware decoding, audio output, interactive UI.
