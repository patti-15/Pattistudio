# Release Guide

1. All P0 tasks of the milestone DONE with evidence; ACCEPTANCE_CRITERIA run recorded in `docs/testing/results/`.
2. `main` CI green; tag `v0.1.0-alpha.N` on the integration commit.
3. Download the `Pattistudio-windows-portable` artifact of the tagged run; zip as
   `Pattistudio-0.1.0-alpha.N-win64.zip`; record SHA-256 in the release notes.
4. Update CHANGELOG.md, PROJECT_STATUS.md, KNOWN_ISSUES.md.
5. Release notes list: what works (verified), what was tested and how, known issues, limitations.
6. Never call a build “Alpha” if acceptance criteria failed; publish it as a development build instead.
Distribution is personal; if a build is shared, include source per LICENSE_REGISTER.md.

## Windows installer and updates (DIST-001)

- `installer/pattistudio.iss` (Inno Setup 6) packs `dist/Pattistudio` into
  `Pattistudio-<version>-Setup.exe`. Per-user install in
  `%LOCALAPPDATA%\Programs\Pattistudio`, no administrator prompt.
- The version is `0.1.<workflow run number>`; it only grows.
- Every CI run builds the setup and its `.sha256` file (artifact
  `Pattistudio-Setup`) and runs the installer test: install, install again
  over it, check that stale program files are removed and that an existing
  `.mlt` project is byte-for-byte unchanged and still renders.
- **Publishing an update:** run the "Windows build" workflow by hand
  (Actions > Windows build > Run workflow, or
  `gh api -X POST repos/patti-15/Pattistudio/actions/workflows/windows-build.yml/dispatches -f ref=<branch>`).
  Only manual runs create the GitHub release `v0.1.<run>` with the setup and
  its `.sha256`.
- The app (`app/src/updatechecker.cpp`) asks
  `api.github.com/repos/patti-15/Pattistudio/releases/latest` 8 s after start.
  It downloads only when the release is newer, verifies size and SHA-256,
  and runs the setup with `/VERYSILENT` when the user picks Install now
  (with `/RELAUNCH`) or when the app closes. Portable copies (no
  `unins000.exe`) only get a status-bar note.
- Update safety: the installer deletes only `{app}\bin`, `{app}\lib` and
  `{app}\share`. Projects, settings (user registry /
  appdata) and thumbnails are outside the program folder. The project format
  stays MLT XML; a format change needs a migration plus an old-project test.
- Not code-signed yet: Windows SmartScreen shows "unknown publisher" for the
  first manual install. Silent updates started by the app are not blocked.
- Turn updates off: `--noupgrade` or the `noupgrade` setting.
