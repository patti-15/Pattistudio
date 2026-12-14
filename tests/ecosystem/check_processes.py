"""Windows process isolation check with temporary media and a separate Studio profile."""

import faulthandler
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shared
from PattiHub import Hub
from pattimage.engine import Document, Layer
from PySide6.QtWidgets import QApplication

os.environ["QT_QPA_PLATFORM"] = "offscreen"
faulthandler.dump_traceback_later(45, exit=True)
app = QApplication([])
studio = Path(sys.argv[1]).resolve()
image = Path(sys.argv[2]).resolve()
assert studio.is_file() and image.is_file()
handles = []
spawn = subprocess.Popen


def tracked(argv, **kwargs):
    kwargs["env"].update(LOCALAPPDATA=tmp, APPDATA=tmp, CUDA_CACHE_DISABLE="1")
    if Path(argv[0]) == studio:
        # Run the editor directly in this fixture so we own its process handle.
        # Normal Hub launches keep Studio's crash-monitor parent intact.
        kwargs["env"]["SHOTCUT_WATCHDOG"] = "1"
        argv[1:1] = ["--appdata", str(profile), "--noupgrade"]
    process = spawn(argv, **kwargs)
    handles.append(process)
    return process


def stop(process):
    if process.poll() is None:
        process.terminate()
    process.wait(timeout=5)


with tempfile.TemporaryDirectory() as tmp:
    shared.LOCAL = Path(tmp)
    profile = Path(tmp) / "profile"
    profile.mkdir()
    video = Path(tmp) / "isolated.mlt"
    video.write_text(
        '<mlt><profile width="1280" height="720" frame_rate_num="30" frame_rate_den="1" progressive="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9"/><producer id="p" out="90"><property name="mlt_service">color</property><property name="resource">blue</property></producer><playlist id="main"><entry producer="p" in="0" out="89"/></playlist></mlt>'
    )
    original = video.read_bytes()
    photo = Path(tmp) / "test.pattimage"
    Document((320, 180), [Layer("Test", text="Test", size=32)]).save(photo)

    def program(name):
        return (studio, []) if name == "studio" else (image, [])

    try:
        with (
            patch.object(shared.subprocess, "Popen", tracked),
            patch.object(shared, "program", program),
            patch.object(shared.QMessageBox, "warning", side_effect=RuntimeError),
        ):
            hub = Hub()
            hub.show()
            hub.select(True)
            hub.open_path(str(video))
            hub.select(False)
            hub.open_path(str(photo))
            assert len(handles) == 2
            for _ in range(100):
                app.processEvents()
                time.sleep(0.2)
                assert all(h.poll() is None for h in handles)
            hub.close()
            stop(handles.pop())
            time.sleep(2)
            assert handles[0].poll() is None
            assert video.read_bytes() == original
            print(
                "PASS Hub launch, 20 seconds both processes, Studio still running after Hub and Pattimage stop, fixture unchanged"
            )
    finally:
        while handles:
            stop(handles.pop())
