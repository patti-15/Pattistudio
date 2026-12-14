# .pattimage version 1

ZIP members include document.json, preview.png and indexed PNG source and mask
files. JSON stores canvas size, ordered layer records, transforms, text, effects
and visibility. A solid background is an ordinary bottom layer. No linked paths,
credentials, transient selection or undo history. The loader reads named members
without extracting them and rejects unknown versions and oversized inputs.
Use trusted local projects during the preview.

Save writes a temporary archive in the destination folder, reopens it and atomically
replaces the target. Dirty nonempty documents autosave every two minutes to
LocalAppData/PattiCreative/Recovery. Use File → Recover autosave after a crash.
Recovery opens as an unsaved copy. Clean close removes that session's recovery file.
