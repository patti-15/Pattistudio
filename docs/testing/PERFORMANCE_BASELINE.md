# Performance Baseline

No performance numbers have been measured on the reference PC yet. Do not quote any.

## Reference hardware (to be confirmed — BLK-005)
GPU: NVIDIA RTX 5060 class (exact model, VRAM, driver: unknown) · RAM: 32 GB · CPU: Intel Core i5 class (model unknown) · Windows build: unknown.

## Scenarios
1. One 1080p60 H.264 clip, full preview resolution.
2. Three 1080p60 video tracks + text + 2 overlapping effects.
3. Four audio tracks + music.
4. 30-minute source file: seek latency (10 random seeks).
5. 4K60 source with proxy.
Record: preview resolution, playback FPS, dropped frames, seek latency, RAM, GPU usage, export time and speed (×realtime) for x264 and NVENC.

## Measurements
| Date | Build | Scenario | Result | Notes |
|---|---|---|---|---|
| — | — | — | — | — |

Non-reference observation: Linux cloud VM (4 vCPU, no GPU), MLT 7.43, x264 veryfast: 570-frame 1080p60 test composition rendered in ~28 s (2026-12-08). Not representative of the owner's PC.
