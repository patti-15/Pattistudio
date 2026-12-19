# .pattimage version 1

ZIP members include document.json, preview.png and indexed PNG source and mask
files. JSON stores canvas size, ordered layer records, transforms, text, effects
and visibility. A solid background is an ordinary bottom layer. No linked paths,
credentials, transient selection or undo history. The loader reads named members
without extracting them and rejects unknown versions and oversized inputs.
Use trusted local projects during the preview.

Save writes a temporary archive in the destination folder, reopens it and atomically
replaces the target. When saving an existing project, Pattimage compares the file
identity, byte length and modification time with the last open or save. If the
file changed or disappeared, use Save As to keep a separate copy. Simultaneous saves are
still possible because the check does not lock the file.

Every two minutes Pattimage checks dirty documents, including a canvas whose
last layer was removed. It skips recompression when the canvas size and immutable
layer records match the last successful recovery snapshot and that file exists.
Failures keep the previous snapshot and the next check retries. Use File →
Recover autosave to open a snapshot from LocalAppData/PattiCreative/Recovery as
an unsaved copy. The copy uses a fresh recovery path. Clean close removes that
session's recovery file.

Opening a project directly from the Recovery folder also creates an unsaved
copy, including when launched from Explorer. Save projects and templates
outside this folder. A Save prompt before opening the current recovery file
preserves both the saved work and the snapshot.
