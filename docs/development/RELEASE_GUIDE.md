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

DIST-002 adds preview executables under PattiCreative and Start menu links
for Patti Hub and Pattimage. The Windows workflow uses an isolated Python
environment, runs apps/package_preview.py and copies the verified bundle
into the portable folder before Inno compilation with /DWithCreative.
Only PattiCreative/_internal is cleared for runtime replacement. Keep
settings, projects, templates and recovery outside the installed runtime.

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
- Patti Hub (`apps/updates.py`) checks `patti-15/pattistudio-releases` and
  `patti-15/Pattistudio`. Studio, Pattimage and PattiConvertor request a
  background check via `PattiHub.exe --check-updates`. Only newer, complete
  releases prompt on startup. The Updates button also reports offline and
  up-to-date status. Portable copies skip installation.
- Update now opens Hub and downloads the suite. Hub verifies size and SHA-256,
  waits for the other suite programs and render processes to exit, then checks
  the file again. Later cancels the wait. Setup uses `/NOCLOSEAPPLICATIONS`,
  `/NORESTART` and `/RELAUNCH`. The suite installer relaunches Hub even when
  the previous Studio updater invoked it. Moving to this release still uses
  the updater already on the machine.
- The installer replaces `{app}\bin`, `{app}\lib`, `{app}\share` and
  the suite runtime `{app}\PattiCreative\_internal`. Projects, settings (user registry /
  appdata) and thumbnails are outside the program folder. The project format
  stays MLT XML; a format change needs a migration plus an old-project test.
- Not code-signed yet: Windows SmartScreen shows "unknown publisher" for the
  first manual install. Silent updates started by the app are not blocked.
- Skip Studio's startup request with `--noupgrade` or the `noupgrade` setting.

### Making the main repository private later

The updater reads releases without signing in, so a private repository is
invisible to it. A token inside the app is not an option (anyone could pull
it out of the exe). Instead, setups also go to a public repository that holds
only release files:

1. Create the public repository `patti-15/pattistudio-releases` on GitHub
   with a README (a release needs at least one commit).
2. Create a fine-grained personal access token with **Contents: Read and
   write** on that repository only, and store it in the main repository as the
   Actions secret `RELEASES_TOKEN` (Settings > Secrets and variables > Actions).
   Never put it in a file.
3. Run the workflow by hand once. It publishes to both repositories.
4. Make sure the installed copy has updated to a build that knows both
   sources (any build from 2026-12-09 on). Then the main repository can go
   private; updates keep coming from the releases repository.
5. GPL: when setups are given to other people, they must be able to get the
   matching source code (for example on request, or a source zip attached to
   the same release).
