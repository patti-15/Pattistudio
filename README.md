# Patti’studio

Personal Windows video editing studio: a Premiere Pro–style editing workflow with
CapCut-style one-click effects, plus gaming and Warspear Online editing tools.
Personal use only. No accounts, no subscriptions, no telemetry.

## Status

[Windows release 0.1.330](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.330) includes the redesigned Hub and Pattimage previews.
This branch also contains separate [Patti Hub and Pattimage preview build instructions](docs/ecosystem/MASTER_ECOSYSTEM.md).
See [project status](docs/development/PROJECT_STATUS.md) for verification limits.

## Architecture (selected)

Patti’studio is a fork of **Shotcut** (Qt 6 + QML UI) running on the **MLT**
multimedia framework with **FFmpeg** for decoding/encoding.
Decision record: [`docs/architecture/ADR-0001-technical-foundation.md`](docs/architecture/ADR-0001-technical-foundation.md).

| Path | Content |
|------|---------|
| `app/` | Application source (Shotcut fork, imported with `git subtree`) |
| `tests/engine/` | Engine-level render tests (MLT + FFmpeg) |
| `scripts/windows/` | Windows packaging |
| `.github/workflows/` | Windows CI build |
| `docs/` | Design, research, architecture, development and test documents |

## Platform

Windows 10/11 x64 (primary target). The code also builds on Linux/macOS
because upstream supports them, but those platforms are not tested here.

## Getting a Windows build

Every push runs the **Windows build** workflow (GitHub Actions →
*Windows build* → artifact `Pattistudio-windows-portable`). Unzip it and run
`Pattistudio.cmd`. It is a portable folder; nothing is installed.

## Building locally

See [`docs/development/BUILD_GUIDE.md`](docs/development/BUILD_GUIDE.md). Short version (MSYS2 UCRT64 shell):

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{cc,cmake,ninja,pkgconf,python,mlt,ffmpeg,fftw,frei0r-plugins} \
  mingw-w64-ucrt-x86_64-qt6-{base,declarative,multimedia,charts,websockets,5compat,svg,imageformats,tools,translations}
cmake -S app -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$PWD/install -DWINDOWS_DEPLOY=OFF
cmake --build build && cmake --install build
scripts/windows/package-msys2.sh install dist/Pattistudio
```

## Tests

```bash
ctest --test-dir build --output-on-failure                    # upstream unit tests (-DSHOTCUT_BUILD_TESTS=ON)
python3 tests/engine/test_render_pipeline.py --melt <melt>    # 1080p60 export, trims, A/V, non-destructive
```

## Documentation

Start with [`AGENTS.md`](AGENTS.md). Main documents:

- Product: [`docs/design/MASTER_DESIGN.md`](docs/design/MASTER_DESIGN.md), [`OUT_OF_SCOPE.md`](docs/design/OUT_OF_SCOPE.md)
- Architecture: [`docs/architecture/TECHNICAL_ARCHITECTURE.md`](docs/architecture/TECHNICAL_ARCHITECTURE.md)
- Research: [`docs/research/FEATURE_COMPATIBILITY_MATRIX.md`](docs/research/FEATURE_COMPATIBILITY_MATRIX.md)
- Work: [`docs/development/TASKS.md`](docs/development/TASKS.md), [`ROADMAP.md`](docs/development/ROADMAP.md)
- Testing: [`docs/testing/TEST_PLAN.md`](docs/testing/TEST_PLAN.md)

## License

GPL-3.0-or-later (see `LICENSE`). Patti’studio is a modified version of
Shotcut © Meltytech, LLC and contributors; MLT is LGPL-2.1/GPL. See
[`docs/research/LICENSE_REGISTER.md`](docs/research/LICENSE_REGISTER.md).
“Shotcut” is the upstream project’s name; Patti’studio is not affiliated with
or endorsed by Meltytech.
