# Video regression boundary

Baseline v0.1.321 passed Windows run 49359530419 including an old-project update
and render. Verify no changes under app/ or its packaging paths since the
baseline. Process isolation has a separate test in HUB_TEST_PLAN. Before shipping,
repeat open, import, timeline playback, keyboard edits, effects, save and export
on a disposable project with Hub and Pattimage open. Verify original media hashes.
A successful launch is insufficient evidence for interactive editing.
