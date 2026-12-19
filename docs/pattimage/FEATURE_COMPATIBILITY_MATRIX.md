# Foundation comparison

Candidate capabilities below come from documentation and source review.
Only the selected libraries were run here. Time and complexity are estimates.

| Strategy | Layers, styles, text and masks | Alpha, transforms, blend and files | Windows, customization, maintenance and cost |
|---|---|---|---|
| A Krita fork | Native editable layers and extensive styles, selection masks and undo | Existing transforms, blends, native saves and codecs | Closest style match, Qt desktop, GPL, large fork and packaging cost |
| A GIMP fork | Editable text, layers, masks, selections and filter stack | GEGL graph, transforms, blends, XCF and export | GTK UI diverges from Studio. GPL fork, high maintenance |
| C GEGL graph | Reusable non-destructive filter nodes, build layer styles and history | Shadows and pixel filters, supply document and text model | LGPL library, additional native graph and plugin deployment |
| C libvips | Demand-driven operations, supply interaction and styles | Large-image pipelines, alpha, composition, codecs | LGPL library, attractive for large files, extra bridge for interactive edits |
| B Qt alone | Widgets, fonts, undo primitives and composition, custom styles | QImage, QPainter transforms and blend modes, custom morphology | Fits existing theme, moderate scope, Qt licensing and deployment |
| B Qt + OpenCV + Pillow | Custom editable stack and history, Qt text, alpha-based style recipes | OpenCV selection morphology and flood fill, Pillow image I/O and transforms, Qt blending | Windows wheels available, focused UI, separate runtime, moderate effort. Must bound memory and preserve editability |

All options need Hub file contracts. No PSD claim. The large editors have
the richest starting feature sets. Their build and redesign costs outweigh
the head start for the mandatory thumbnail workflow.
