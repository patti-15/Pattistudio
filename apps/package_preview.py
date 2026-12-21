"""Build and verify desktop tools in an isolated Python environment."""
import os
import shutil
import subprocess
import sys
from importlib.metadata import distribution
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APPS = ROOT / "apps"


def notices(folder):
    dest = folder / "Notices"
    dest.mkdir(exist_ok=True)
    shutil.copyfile(ROOT / "LICENSE", dest / "GPL-3.0.txt")
    shutil.copyfile(APPS / "LGPL-3.0.txt", dest / "LGPL-3.0.txt")
    shutil.copyfile(Path(sys.base_prefix) / "LICENSE.txt", dest / "Python.txt")
    lines = [
        "Patti Creative desktop preview",
        "Source and build instructions: https://github.com/patti-15/Pattistudio",
        "Use the release tag corresponding to the installed Studio version.",
        "Qt, PySide6 and Shiboken are dynamically loaded. You may replace the",
        "libraries and debug changes to them under the included LGPL terms.",
        "Qt sources: https://download.qt.io/archive/qt/",
        "Qt for Python: https://code.qt.io/cgit/pyside/pyside-setup.git/",
        "Python: https://www.python.org/downloads/",
        sys.version,
    ]
    for package in ("PySide6-Essentials", "shiboken6", "Pillow", "numpy",
                    "opencv-python-headless", "pyinstaller", "packaging",
                    "yt-dlp", "yt-dlp-ejs", "deno", "psutil"):
        dist = distribution(package)
        lines.append(f"{package} {dist.version}  https://pypi.org/project/{package}/{dist.version}/")
        count = 0
        for member in dist.files or []:
            if ".dist-info/" not in str(member) or not member.name.lower().startswith(
                ("license", "copying", "notice", "metadata")
            ):
                continue
            target = dest / package / Path(*member.parts[1:])
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(member.locate(), target)
            count += member.name != "METADATA"
        if not count:
            raise RuntimeError(f"No notices found for {package}")
    (dest / "README.txt").write_text("\n".join(lines)+"\n", encoding="utf-8")
    files = sorted(str(f.relative_to(folder)) for f in folder.rglob("*") if f.is_file())
    if any("opencv_videoio_ffmpeg" in f.lower() for f in files):
        raise RuntimeError("Unexpected video backend")
    (dest / "inventory.txt").write_text("\n".join(files)+"\n", encoding="utf-8")


def main():
    out = Path(sys.argv[1]).resolve()
    os.chdir(ROOT)
    subprocess.run([sys.executable, "tests/ecosystem/test_convertor.py"], check=True, timeout=60)
    # Built-in Empatti thumbnail templates are generated, not committed.
    subprocess.run([sys.executable, "scripts/elements/make_thumbnail_templates.py"],
                   check=True, timeout=300)
    subprocess.run([sys.executable, "tests/ecosystem/test_editor.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_effect_stack.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_templates.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_motion.py"], check=True, timeout=300)
    subprocess.run([sys.executable, "tests/ecosystem/test_generators.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_amplify.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_updates.py"], check=True, timeout=120)
    subprocess.run([sys.executable, "tests/ecosystem/test_cutout.py"], check=True, timeout=180)
    subprocess.run([sys.executable, "tests/ecosystem/test_video_cutout.py"], check=True, timeout=300)
    subprocess.run([sys.executable, "tests/ecosystem/test_animated_fx.py"], check=True, timeout=300)
    subprocess.run([sys.executable, "-m", "PyInstaller", "--distpath", str(out),
                    "--workpath", str(out.parent / "creative-build"),
                    "apps/desktop.spec"], check=True)
    bundle = out / "PattiCreative"
    notices(bundle)
    for name in ("PattiHub.exe", "Pattimage.exe", "PattiConvertor.exe"):
        subprocess.run([bundle / name, "--self-test"], check=True, timeout=60)
    print("All frozen desktop self-tests passed")


if __name__ == "__main__":
    main()
