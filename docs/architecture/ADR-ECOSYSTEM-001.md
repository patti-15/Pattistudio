# ECO-001 · Keep the editor independent

Accepted for the prototype on feature/eco-hub-pattimage. Baseline v0.1.321,
Windows run 49359530419 and SHA-256 in HANDOFF 8j. The active integration
branch is claude/project-thread-b1qin0. The main branch is not the editor.

app/ is a C++ Shotcut fork built by CMake and MSYS2 with Qt 6 Widgets/QML,
MLT and FFmpeg. main.cpp takes positional resources and schedules showHome
when none are supplied. MainWindow owns the HomeScreen and thumbnail saving.
HomeScreen in widgets/homescreen.cpp filters the QSettings recent.ini list
to .mlt projects and provides a sidebar, presets, search and sorting.
Studio has its own assets, settings, updater and engine. Preserve them all.
Unresolved items include manual transform dock sync, score history undo and
the optional missing effect services. See HANDOFF 8h–8k.

Use two extra local processes under apps/. No server or shared writable video
configuration. Studio stays installable separately. Reject a startup rewrite
because it changes a working path and ties the launcher to MLT initialization.
An independent Hub can fail without affecting open projects.
