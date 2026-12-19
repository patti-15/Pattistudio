# Feature Compatibility Matrix

Categories: READY · MINOR ADAPTATION · MAJOR ADAPTATION · CUSTOM IMPLEMENTATION · UNSUPPORTED · UNVERIFIED.
Evidence: “src” = found in source; “run” = executed here; “doc” = release notes; blank = judgement.
Shotcut column is the selected base. No percentages are claimed.

| Feature | Shotcut (selected) | Kdenlive | Evidence / notes |
|---|---|---|---|
| Media import (video/audio/image) | READY | READY | src |
| Frame-accurate seek / trim | READY | READY | run: MLT in/out exact (570-frame test) |
| Multi-track timeline, unlimited tracks | READY | READY | src |
| Split / delete / ripple delete / move | READY | READY | src |
| Free vs magnetic timeline switch | MINOR ADAPTATION | MINOR ADAPTATION | Shotcut ripple toggles exist (Ctrl+R) |
| Selection / Razor tool modes | MAJOR ADAPTATION | READY | Shotcut has actions, not tool modes |
| Ripple / Rolling / Slip / Slide tools | MAJOR ADAPTATION | READY | Kdenlive `ProjectTool` enum |
| Rate Stretch tool | MAJOR ADAPTATION | MINOR ADAPTATION | Shotcut speed in properties |
| Hand / Zoom tools | MINOR ADAPTATION | MINOR ADAPTATION | |
| Undo / Redo | READY | READY | src |
| Save / load project (MLT XML) | READY | READY | src |
| Autosave / crash recovery | READY | READY | `autosavefile.cpp` |
| Recent projects / home screen | MINOR ADAPTATION | MINOR ADAPTATION | Shotcut Recent dock; no start screen |
| MP4 H.264 export 1080p60 | READY | READY | run (Linux, MLT 7.43) |
| H.265 / AV1 / WebM / MOV / ProRes alpha / GIF / PNG seq / WAV / MP3 | UNVERIFIED | UNVERIFIED | presets exist (src); Windows codec set pending CI |
| HW encoding (NVENC) | MINOR ADAPTATION | MINOR ADAPTATION | src presets; needs RTX test |
| HW decoding | MINOR ADAPTATION | MINOR ADAPTATION | doc: Shotcut 26.1 |
| GPU effects | UNVERIFIED | UNVERIFIED | movit/libplacebo availability on MSYS2 unknown |
| Preview resolution scaling | READY | READY | Shotcut preview scaling (src) |
| Proxies | READY | READY | `proxymanager.cpp` |
| Keyframes (transform, opacity, filter params) | READY | READY | src |
| Easing presets | MINOR ADAPTATION | MINOR ADAPTATION | |
| Animation preset library (35) | CUSTOM IMPLEMENTATION | CUSTOM IMPLEMENTATION | |
| Effects as independent timeline blocks | MINOR ADAPTATION | MAJOR ADAPTATION | Shotcut Adjustment Clip (MLT ≥ 7.41) |
| Effect scope: clip / track / composition | MINOR ADAPTATION | MINOR ADAPTATION | clip + track filters + adjustment clip |
| Adjustment layers | READY | MAJOR ADAPTATION | Shotcut Adjustment Clip |
| Nested sequences | MAJOR ADAPTATION | READY | Shotcut: “Open MLT project as clip (nested)” only |
| Speed constant / curves | READY | READY | `speed`, `time_remap` filters |
| Speed ramp presets | MINOR ADAPTATION | MINOR ADAPTATION | presets over time remap |
| Pitch preservation | READY | READY | rubberband (MLT) |
| Transitions (dissolve, wipes) | READY | READY | luma/mix; run |
| Text (fonts, outline, shadow, bg) | READY | READY | richtext/dynamictext |
| Text animations | MINOR ADAPTATION | MAJOR ADAPTATION | typewriter exists |
| Shapes | MAJOR ADAPTATION | MINOR ADAPTATION | Kdenlive titler; Shotcut via Glaxnimate/qtext |
| Masks (shape, feather, invert) | READY | READY | mask_* filters |
| Blend modes | READY | READY | blend_mode, track blending |
| Chroma key + spill | READY | READY | mask_chromakey, spillsuppress |
| Transparent PNG | READY | READY | run (alpha verified) |
| Lottie | READY | MINOR ADAPTATION | doc: Shotcut 26.6 |
| Audio volume/mute/pan/solo | READY | READY | solo = “toggle other tracks mute” |
| Waveform, fades | READY | READY | |
| Normalize / limiter / ducking | READY | MINOR ADAPTATION | doc: ducking 26.9; LADSPA on Windows UNVERIFIED |
| Audio FX list (reverb, echo, pitch, low/high pass…) | MINOR ADAPTATION | MINOR ADAPTATION | radio/telephone/underwater/robot = presets |
| Beat detection / markers | CUSTOM IMPLEMENTATION | CUSTOM IMPLEMENTATION | |
| Markers (named, colored) | READY | READY | |
| Scene/silence/black detection | CUSTOM IMPLEMENTATION | MINOR ADAPTATION | ffmpeg filters (scdet, silencedetect, blackdetect) usable |
| Motion tracking + attach | MINOR ADAPTATION | MINOR ADAPTATION | OpenCV tracker filter; attach = new |
| Auto subtitles (English) | READY | READY | whisper.cpp; model download handling to check |
| AI help chat | MINOR ADAPTATION | UNSUPPORTED | Shotcut Coproducer; key storage must move to OS store |
| Timer / stopwatch / countdown | MINOR ADAPTATION | UNSUPPORTED | `timer` filter; source-time mode = custom |
| Relink missing media | READY | READY | `mltxmlchecker.cpp` |
| Collect Files | UNVERIFIED | READY | |
| Configurable shortcuts | READY | READY | |
| Premiere-style layout / premium theme | MAJOR ADAPTATION | MAJOR ADAPTATION | |
| Windows build complexity | lower (Qt + MLT) | higher (Qt 6.10 + KF6) | MSYS2 packages exist for both |
| Automated tests | weak (8 unit tests) | stronger (53 files) | |
| License | GPL-3.0+ | GPL-3.0 | both fine for personal use |
