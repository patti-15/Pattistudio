"""Find MLT's melt for the optional render checks."""

import os
import shutil
import subprocess


def find_melt():
    """MELT=<path>, else `melt` on PATH if it is MLT's (WiX Toolset also ships
    a melt.exe, which is on PATH on the Windows CI runners). None if absent."""
    if os.environ.get("MELT"):
        return os.environ["MELT"]
    melt = shutil.which("melt")
    if not melt:
        return None
    try:
        probe = subprocess.run([melt, "-version"], check=False, capture_output=True,
                               text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return None
    return melt if "meltytech" in (probe.stdout + probe.stderr).lower() else None
