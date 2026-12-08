# Project Format

- File: MLT XML, extension `.mlt` (upstream). Patti’studio keeps `.mlt` for Alpha so projects stay
  openable by stock Shotcut/melt (useful for recovery). A Patti’studio extension (e.g. `.patti`) may be
  introduced later only as the same XML.
- Root `<mlt>` with `<profile>`, producers (media), playlists (tracks, main bin), `<tractor>` main timeline.
- Upstream metadata uses `shotcut:*` properties. Patti’studio-specific metadata uses `pattistudio:*`
  properties (e.g. `pattistudio:track_kind`). Unknown properties are preserved by MLT.
- Media are referenced by path (relative when inside the project folder). No automatic copying.
- Credentials, API keys and machine-specific secrets are **never** written to project files.
- Autosave files live in AppData `autosave/` and are separate from undo history.
- Versioning: add `pattistudio:format_version` on the main tractor when the first Patti’studio-only
  property is introduced (start at 1).
