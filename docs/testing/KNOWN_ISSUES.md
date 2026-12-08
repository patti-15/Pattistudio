# Known Issues

| ID | Issue | Severity | Status |
|---|---|---|---|
| KI-001 | Some UI strings may still say “Shotcut” (filter help links, QML panels not using qsTr, forum links) | Low | Open (UI-003 sweep done for tr()/.ui) |
| KI-002 | AI API key stored in plain settings (registry) | Medium | Open (AI-001); do not enter a real key yet |
| KI-003 | Audio filters based on LADSPA (reverb, delay, limiter, compressor, EQ, low/high pass) may be unavailable in the MSYS2 build | Medium | Unverified (TEST-002) |
| KI-004 | GPU (movit) effects availability unknown on Windows build | Low | Unverified |
| KI-005 | Editing is still possible during export (requirement: locked) | Low | Open (RENDER-003) |
| KI-006 | Settings/AppData folders still use upstream internal names for data (`share/shotcut`) inside the app folder | Info | By design (merge cost) |
