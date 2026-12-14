# Pattimage implementation

[Decision](../architecture/ADR-PATTIMAGE-001.md) · [Comparison](FEATURE_COMPATIBILITY_MATRIX.md)
· [Research](OPEN_SOURCE_RESEARCH.md)

Pattimage.py coordinates a single document. canvas.py maps mouse events into
document pixels. dialogs.py hosts settings and live effects. engine.py shares
one render path between preview and export. The first implementation uses
8-bit RGBA with assumed sRGB, CPU processing and no full ICC conversion.
The warm layer cache keeps up to 256 MiB of transformed content. History shares
unchanged rasters and prunes snapshots around 512 MiB or 99 entries.
Full-canvas compositing, preview thumbnails and large filters are still synchronous.
Review [layers](LAYER_SYSTEM.md), [effects](LAYER_STYLE_SYSTEM.md),
[selections](SELECTION_SYSTEM.md), [text](TEXT_SYSTEM.md) and [format](PROJECT_FORMAT.md).
