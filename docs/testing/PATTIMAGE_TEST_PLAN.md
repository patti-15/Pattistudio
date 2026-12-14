# Editor verification

Use tests/ecosystem/test_editor.py for alpha, GUI, Hub and file workflows. Use
tests/ecosystem/benchmark.py for the [baseline](PATTIMAGE_PERFORMANCE_BASELINE.md).
Run the packaged editor with --self-test to create a temporary project, reopen
and export it. For manual review use a real owner-supplied sprite, multi-line
Turkish title, non-square source, masks and simultaneous effects. Compare each
zoom setting, reset, cancel, reopen and crash recovery. Do not replace originals.
