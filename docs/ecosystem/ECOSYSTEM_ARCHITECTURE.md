# Process boundaries

[Baseline](../architecture/ADR-ECOSYSTEM-001.md) · [Hub decision](../architecture/ADR-HUB-001.md) · [Editor decision](../architecture/ADR-PATTIMAGE-001.md).

Hub and Pattimage use separate event loops and processes. The launch path uses local file
arguments. Studio keeps the existing Qt/MLT and FFmpeg install. Pattimage loads no MLT
libraries. [Shared services](SHARED_SERVICES.md) cover local settings, identity and launch.
See [transfer boundaries](APP_INTEGRATION.md) and [design tokens](SHARED_DESIGN_SYSTEM.md).
