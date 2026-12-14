# Launcher lifecycle

PattiHub.py owns the window. shared.program resolves the selected target on launch.
subprocess.Popen receives a list of arguments with shell execution disabled. Failure
shows a dialog. Hub is safe to close after launch. No instance reuse yet.
[Decision](../architecture/ADR-HUB-001.md).
