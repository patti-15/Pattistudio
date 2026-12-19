# Blockers

| ID | Blocker | Impact | Owner action needed | Status |
|---|---|---|---|---|
| BLK-001 | No Windows machine in the development environment; Windows verification only via CI (no GPU) | NVENC, hardware decoding, real playback FPS and UI feel cannot be verified by the agent | Owner runs portable builds on the reference PC and reports results | OPEN |
| BLK-002 | Qt online installer host blocked in the cloud dev environment | No local Linux build of the app (engine tests still run) | none | OPEN (workaround: CI) |
| BLK-003 | Licensed SFX library (100–150 assets) and Warspear assets need sources with documented rights | AUDIO-011, gaming library | Owner to approve asset sources (e.g. CC0 packs) | OPEN (not needed for Alpha) |
| BLK-004 | Original 130-question list not in repository | Decision register is per group, not per question | Owner may provide the list | OPEN (non-blocking) |
| BLK-005 | Reference hardware details (exact GPU model, driver, Windows build) unconfirmed | Performance claims | Owner shares `dxdiag` summary or Settings → About | OPEN |
