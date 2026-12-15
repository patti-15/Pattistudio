# Mandatory workflow status

The automated workflow imports a background, transparent synthetic foreground
and item into a 1280×720 document. It reorders and scales, duplicates, issues
a real Ctrl-click, contracts by 5 px, deletes, checks a retained boundary and
undo/redo, stacks styles, edits title content, adjusts the background and
saves. A second editor window reloads the file. PNG pixel equality and JPEG
and WebP decoding, dimensions and a sample pixel are checked. Other tests
exercise holes, partial alpha, off-canvas rotation, feather, zero fill, blend
mode execution, style reset, unknown versions and failed atomic replacement.

Open acceptance work includes real thumbnail art, all controls through mouse
and keyboard rather than method calls, visual comparison of lossy exports,
and more destructive edge cases. No production claim.

The restart regression exits a separate Python process immediately after
autosaving. A fresh process opens the snapshot, edits its text layer and saves
a separate project. The test checks the foreground pixel including alpha, the
original snapshot bytes and cleanup of the second recovery file.
