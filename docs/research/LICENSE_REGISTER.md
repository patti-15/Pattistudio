# License Register

## Hub and Pattimage local preview

See [dependency register](DEPENDENCY_REGISTER.md) for versions and sources.
Before redistributing, inventory the exact bundled DLLs and plugins, include
runtime, wheel and codec notices, Qt module license texts and applicable
source and relinking information. Review Python, NumPy and Pillow notices,
OpenCV LICENSE-3RD-PARTY.txt and PyInstaller's bootloader exception.
No third-party game art or fonts are bundled. Public packaging remains open.

Patti’studio is a modified version of Shotcut and is therefore distributed under
**GPL-3.0-or-later** (root `LICENSE`). Personal use has no distribution obligations,
but if a build is ever given to someone else:
- provide the complete corresponding source (this repository at the build commit);
- keep upstream copyright notices (`app/` file headers, About dialog credits);
- keep `COPYING.txt` in the portable folder (done by `scripts/windows/package-msys2.sh`);
- FFmpeg/x264/x265 GPL builds impose GPL on the bundle (compatible).
The project can **not** later be relicensed as proprietary without replacing GPL code.

| Component | License | Notices required | Restrictions |
|---|---|---|---|
| Shotcut code (`app/`) | GPL-3.0-or-later | keep headers, COPYING | name “Shotcut” is upstream's; we use Patti’studio branding |
| Patti’studio additions | GPL-3.0-or-later | — | — |
| Lucide icons (`assets/icons/lucide/*.svg`, rendered to `app/icons/pattistudio/`) | ISC | keep `assets/icons/lucide/LICENSE` | none; GPL-compatible |
| MLT | LGPL-2.1+ (core), GPL (some modules) | yes | — |
| Qt 6 | LGPL-3.0 (used) | yes; allow relinking (DLLs satisfy this) | — |
| FFmpeg (MSYS2) | GPL (as configured) | yes | — |
| frei0r | GPL-2.0+ | yes | — |
| Upstream icons (Oxygen etc. in `app/icons`) | LGPL / CC (per upstream) | yes | review before replacing |

## Bundled assets

| Asset | Source | License / permission | Files |
|---|---|---|---|
| Patti’studio logo (red “P” player icon) | Provided by the project owner, 2026-12-08 | Owner-provided for this project | `assets/branding/pattistudio-logo-original.png` (original), derived: `assets/branding/pattistudio-logo-512.png`, `app/icons/pattistudio-logo-*.png`, `app/packaging/windows/pattistudio.ico` |

Other assets: none yet. Every future SFX, font, image, Lottie or Warspear-related asset needs a row
here (source, license, proof of permission) **before** it is committed. Warspear Online
game assets may not be bundled without the rights holder's authorization.
