# Independent processes share one local runtime.
import sys
import ssl
from PyInstaller.utils.hooks import copy_metadata
from pathlib import Path
root = Path(SPECPATH)
targets = []
for name in ("PattiHub", "Pattimage", "PattiConvertor"):
    extra = []
    if name == "PattiConvertor":
        extra = [(str(Path(sys.executable).with_name("deno.exe")), ".")] + copy_metadata("yt-dlp-ejs")
        # Some managed Python builds require a trust policy file next to ssl.py.
        policy = Path(ssl.__file__).with_name("codex-rejected-cas.pem")
        if policy.is_file():
            extra.append((str(policy), "."))
    a = Analysis([str(root/(name+".py"))], pathex=[str(root)],
                 datas=extra + [(str(root/"brand"),"brand"),
                        (str(root/"templates"),"templates"),
                        (str(root.parent/"assets/icons/lucide"),"lucide"),
                        (str(root.parent/"app/icons/pattistudio-logo-256.png"),"brand")],
                 excludes=["tkinter","matplotlib","pandas","IPython","scipy","pytest","torch",
                           "PySide6.QtWebEngineCore","PySide6.QtQml","PySide6.QtQuick"])
    # Image-only OpenCV operations never need the optional video backend.
    a.binaries = [item for item in a.binaries if "opencv_videoio_ffmpeg" not in item[0].lower()]
    exe = EXE(PYZ(a.pure), a.scripts, [], exclude_binaries=True, name=name,
              icon=str(root/"brand"/(name+".png")),
              debug=False, strip=False, upx=False, console=False)
    targets.extend([exe,a.binaries,a.datas])
coll = COLLECT(*targets, strip=False, upx=False, name="PattiCreative")
