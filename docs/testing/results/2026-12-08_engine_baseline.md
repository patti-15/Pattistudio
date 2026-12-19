# Engine baseline — 2026-12-08

Environment: Ubuntu 24.04 cloud VM, 4 vCPU, 15 GB RAM, no GPU. MLT built from source
`9b33b62a` (reports 7.43.0), FFmpeg 6.1 (Ubuntu), frei0r 1.8. Qt services run under `xvfb-run`.

Command:
```
LD_LIBRARY_PATH=/opt/mlt/lib xvfb-run -a python3 -I tests/engine/test_render_pipeline.py --melt /opt/mlt/bin/melt
```
Output (abridged):
```
PASS video codec h264 (got h264)
PASS 1920x1080 (got 1920x1080)
PASS 60 fps (got 60/1)
PASS 570 frames (got 570)
PASS one audio stream
PASS audio/video duration delta < 100 ms (9.500s vs 9.514s)
PASS transparent PNG composited (pixel rgb=254,126,0)
PASS source media unchanged
0 failure(s)
```
Findings during the experiment:
- Without a display, MLT Qt services (qimage, qtext) fail; use `xvfb-run` on Linux CI. Not an issue on Windows.
- frei0r filters are silently skipped when the frei0r plugin package is missing (`melt -query filters`
  shows none). The Windows bundle must ship `lib/frei0r-1`.
- The first test PNG was itself fully transparent (FFmpeg `drawbox` on RGBA keeps alpha 0) — fixed in the test generator.
