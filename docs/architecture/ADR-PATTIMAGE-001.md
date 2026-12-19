# IMG-001 · Focused Qt editor with existing imaging libraries

Accept strategy B for the isolated Windows prototype. See the
[comparison](../pattimage/FEATURE_COMPATIBILITY_MATRIX.md) and
[experiments](../pattimage/OPEN_SOURCE_RESEARCH.md). Use PySide6 for native
widgets, typography and composition. Use OpenCV CPU morphology for alpha,
Pillow for RGBA buffers and codecs and NumPy for array interchange. Use the
same compositing path for export and preview. Store source pixels separately
from transforms and styles. Build a self-contained versioned .pattimage
archive and use atomic replacement. Keep editable text with font references.
Tradeoffs include runtime size, RGBA memory pressure and system font differences.
Revisit tiles and workers based on measured interactive performance.
