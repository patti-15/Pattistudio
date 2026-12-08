# Release Guide

1. All P0 tasks of the milestone DONE with evidence; ACCEPTANCE_CRITERIA run recorded in `docs/testing/results/`.
2. `main` CI green; tag `v0.1.0-alpha.N` on the integration commit.
3. Download the `Pattistudio-windows-portable` artifact of the tagged run; zip as
   `Pattistudio-0.1.0-alpha.N-win64.zip`; record SHA-256 in the release notes.
4. Update CHANGELOG.md, PROJECT_STATUS.md, KNOWN_ISSUES.md.
5. Release notes list: what works (verified), what was tested and how, known issues, limitations.
6. Never call a build “Alpha” if acceptance criteria failed; publish it as a development build instead.
Distribution is personal; if a build is shared, include source per LICENSE_REGISTER.md.
