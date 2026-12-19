# Layers

Document.layers is a bottom-first tuple of immutable Layer records. Replace records
and allocate new pixels before edits. Unchanged image buffers can be reused by
undo, duplication and cached rendering. The list reverses display order. Move the
active layer using arrows or edit its geometry with the canvas and Properties.
Opacity affects the complete result. Fill changes the source before styling.
Raster shapes use image layers. Groups, multi-select and editable paths remain open.
