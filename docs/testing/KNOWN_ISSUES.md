# Known Issues

| ID | Issue | Severity | Status |
|---|---|---|---|
| KI-001 | Many UI strings and the About dialog still say “Shotcut” | Low | Open (UI-003) |
| KI-002 | AI API key stored in plain settings (registry) | Medium | Open (AI-001); do not enter a real key yet |
| KI-003 | Audio filters based on LADSPA (reverb, delay, limiter, compressor, EQ, low/high pass) may be unavailable in the MSYS2 build | Medium | Unverified (TEST-002) |
| KI-004 | GPU (movit) effects availability unknown on Windows build | Low | Unverified |
| KI-005 | Editing is still possible during export (requirement: locked) | Low | Open (RENDER-003) |
| KI-006 | Settings/AppData folders still use upstream internal names for data (`share/shotcut`) inside the app folder | Info | By design (merge cost) |
