"""Cut out a moving character from a video. Run python tests/ecosystem/test_video_cutout.py."""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import cv2
import numpy as np
import shiboken6
from Pattimage import Editor
from pattimage import video_cutout
from pattimage.dialogs import BoxPicker
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication

W, H, FRAMES = 320, 180, 30


def character_at(frame, x, y):
    cv2.circle(frame, (x + 20, y + 15), 13, (150, 190, 230), -1)  # head
    cv2.rectangle(frame, (x + 5, y + 28), (x + 35, y + 80), (40, 40, 190), -1)  # body


def make_video(path):
    rng = np.random.default_rng(5)
    out = cv2.VideoWriter(str(path), cv2.VideoWriter_fourcc(*"MJPG"), 30, (W, H))
    truths = []
    for i in range(FRAMES):
        yy = np.linspace(0, 1, H)[:, None, None]
        bg = np.array([40, 90, 50]) * (1 - yy) + np.array([90, 50, 20]) * yy
        frame = np.clip(np.broadcast_to(bg, (H, W, 3)) + rng.normal(0, 6, (H, W, 3)), 0, 255)
        frame = frame.astype(np.uint8)
        x, y = 40 + i * 6, 50  # walks to the right
        character_at(frame, x, y)
        truth = np.zeros((H, W), np.uint8)
        character_at(truth, x, y)
        truths.append(truth > 0)
        out.write(frame)
    out.release()
    return truths


class VideoCutout(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        cls.video = cls.root / "walk.avi"
        cls.truths = make_video(cls.video)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def iou(self, alpha, truth):
        m = alpha > 127
        return (m & truth).sum() / max((m | truth).sum(), 1)

    def test_follows_the_character(self):
        frames, fps, count = video_cutout.cut_out(self.video, (36, 46, 48, 92), self.root / "a")
        self.assertEqual((count, round(fps)), (FRAMES, 30))
        scores = []
        for i in (0, FRAMES // 2, FRAMES - 1):
            rgba = cv2.imread(str(frames / f"{i + 1:05d}.png"), cv2.IMREAD_UNCHANGED)
            self.assertEqual(rgba.shape, (H, W, 4))
            scores.append(self.iou(rgba[..., 3], self.truths[i]))
        self.assertGreater(min(scores), 0.7, scores)
        # Cancel stops at once.
        with self.assertRaises(InterruptedError):
            video_cutout.cut_out(self.video, (36, 46, 48, 92), self.root / "b",
                                 progress=lambda done, total: False)

    def test_box_again_on_a_later_frame(self):
        """A box on a later frame puts the cut back on the character when it
        jumps (the tracker alone would stay behind)."""
        video = self.root / "jump.avi"
        rng = np.random.default_rng(7)
        out = cv2.VideoWriter(str(video), cv2.VideoWriter_fourcc(*"MJPG"), 30, (W, H))
        truths = []
        for i in range(20):
            frame = np.clip(np.full((H, W, 3), (60, 80, 50), np.float64)
                            + rng.normal(0, 6, (H, W, 3)), 0, 255).astype(np.uint8)
            x = 30 if i < 10 else 230  # teleports on frame 10
            character_at(frame, x, 50)
            truth = np.zeros((H, W), np.uint8)
            character_at(truth, x, 50)
            truths.append(truth > 0)
            out.write(frame)
        out.release()
        first, keys = video_cutout.parse_boxes("0:26,46,48,92;10:226,46,48,92")
        self.assertEqual((first, keys), ((26, 46, 48, 92), {10: (226, 46, 48, 92)}))
        frames, _fps, _n = video_cutout.cut_out(video, first, self.root / "k", keys=keys)
        for i in (5, 12, 19):
            rgba = cv2.imread(str(frames / f"{i + 1:05d}.png"), cv2.IMREAD_UNCHANGED)
            self.assertGreater(self.iou(rgba[..., 3], truths[i]), 0.6, i)
        with self.assertRaises(ValueError):
            video_cutout.parse_boxes("10:1,2,3,4")

    def test_lightning_aura(self):
        plain, _fps, _n = video_cutout.cut_out(self.video, (36, 46, 48, 92), self.root / "p",
                                               max_frames=2)
        aura, _fps, _n = video_cutout.cut_out(self.video, (36, 46, 48, 92), self.root / "a",
                                              max_frames=2, aura="Electric Blue")

        def visible(folder):
            data = np.frombuffer((folder / "00002.png").read_bytes(), np.uint8)
            return (cv2.imdecode(data, cv2.IMREAD_UNCHANGED)[..., 3] > 60).sum()

        self.assertGreater(visible(aura), visible(plain) * 1.1)
        fire, _fps, _n = video_cutout.cut_out(self.video, (36, 46, 48, 92), self.root / "f",
                                              max_frames=2, aura="Fire")
        self.assertGreater(visible(fire), visible(plain) * 1.05)

    def test_matte_edges_and_translation(self):
        mask = np.zeros((60, 60), np.uint8)
        mask[15:45, 15:45] = 255
        self.assertLess(video_cutout._edge(mask, 0, -2).sum(), mask.sum())
        self.assertGreater(video_cutout._edge(mask, 0, 2).sum(), mask.sum())
        self.assertGreater(video_cutout._edge(mask, 1.2, 0)[14, 25], 0)
        for dx, dy in ((-10, 5), (10, -6), (0, 0), (80, 2), (-4, -12)):
            ref = cv2.warpAffine(mask, np.float32([[1, 0, dx], [0, 1, dy]]), (60, 60))
            np.testing.assert_array_equal(video_cutout._shift(mask, dx, dy), ref)

    def test_mask_preview_and_preserve_existing_output(self):
        for quality in ("fast", "balanced", "detail"):
            output = self.root / f"{quality}.png"
            args = [str(self.video), "66,46,48,92", "0.1667", "0", str(output),
                    "None", quality, "0", "0"]
            self.assertEqual(video_cutout.run_job(args), 0)
            rgba = cv2.imdecode(np.fromfile(output, np.uint8), cv2.IMREAD_UNCHANGED)
            self.assertGreater(self.iou(rgba[..., 3], self.truths[5]), .8)
            self.assertEqual(set(np.unique(rgba[..., 3])), {0, 255})
            previous = output.read_bytes()
            self.assertEqual(video_cutout.run_job(args), 1)
            self.assertEqual(output.read_bytes(), previous)
        self.assertFalse(list(self.root.glob("patti-cut-*")))

    def test_guided_path_and_cancel(self):
        first, last = (36, 46, 48, 92), (210, 46, 48, 92)
        anchors = {0: first, 29: last}
        self.assertEqual(video_cutout._guided_box(10, anchors, [0, 29]), (96, 46, 48, 92))
        self.assertEqual(video_cutout._guided_box(32, anchors, [0, 29]), last)
        frames, _, count = video_cutout.cut_out(self.video, first, self.root / "guided",
                                                keys={29: last}, guided=True)
        self.assertEqual(count, 30)
        for index in (0, 5, 10, 15, 20, 25, 29):
            rgba = cv2.imread(str(frames / f"{index + 1:05d}.png"), cv2.IMREAD_UNCHANGED)
            self.assertGreater(self.iou(rgba[..., 3], self.truths[index]), .8)
        output = self.root / "cancel.mov"
        output.with_suffix(".mov.cancel").touch()
        args = [str(self.video), "0:36,46,48,92;29:210,46,48,92", "0", "1", str(output),
                "None", "balanced", "1.2", "0", "guided"]
        self.assertEqual(video_cutout.run_job(args), 1)
        self.assertIn("Cancelled", output.with_suffix(".mov.progress").read_text())
        self.assertFalse(output.exists())
        self.assertFalse(list(self.root.glob("patti-cut-*")))

    def test_bad_box_does_not_leave_a_partial_file(self):
        output = self.root / "invalid.png"
        args = [str(self.video), "290,160,95,70", "0", "0", str(output), "None"]
        self.assertEqual(video_cutout.run_job(args), 1)
        self.assertFalse(output.exists())
        self.assertFalse(list(self.root.glob("patti-cut-*")))

    def test_studio_job(self):
        """Patti'studio runs the cut-out in Pattimage.exe without a window,
        from the clip's in-point, and reads the progress file."""
        if not shutil.which("ffmpeg"):
            self.skipTest("ffmpeg is needed to pack the clip")
        out = self.root / "job" / "walk cutout.mov"
        out.parent.mkdir()
        code = video_cutout.run_job(
            [str(self.video), "66,46,48,92", "0.1667", "0.5", str(out), "None"])
        lines = (out.parent / "walk cutout.mov.progress").read_text().splitlines()
        self.assertEqual(code, 0, lines)
        self.assertEqual(lines[-1], f"done {out}")
        self.assertEqual(lines[0], "progress 1 15")
        self.assertTrue(out.is_file())
        self.assertEqual(video_cutout.run_job(["too", "few"]), 2)

    def test_turkish_folder(self):
        folder = self.root / "video müzikleri ğüşiöç"
        folder.mkdir()
        video = folder / "yürüyüş.avi"
        shutil.copy(self.video, video)
        frames, _fps, count = video_cutout.cut_out(video, (36, 46, 48, 92), folder / "kesim",
                                                   max_frames=3)
        self.assertEqual(count, 3)
        data = np.frombuffer((frames / "00001.png").read_bytes(), np.uint8)
        self.assertEqual(cv2.imdecode(data, cv2.IMREAD_UNCHANGED).shape[2], 4)

    def test_pack_and_editor(self):
        ffmpeg = shutil.which("ffmpeg")
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        picker = BoxPicker(w, video_cutout.first_frame(self.video))
        with self.assertRaises(ValueError):
            picker.box()
        picker.set_box(36, 46, 48, 92)
        box = picker.box()
        mask = picker.check_cut()
        self.assertGreater((mask > 127).sum(), 1000)
        self.assertLessEqual(max(abs(a - b) for a, b in zip(box, (36, 46, 48, 92), strict=True)), 2)
        shiboken6.delete(picker)
        out = self.root / "walk cutout.mov"
        result = w.cut_out_video(str(self.video), box, out)
        if ffmpeg:
            self.assertEqual(result, out)
            self.assertTrue(out.is_file())
            self.assertFalse((self.root / "walk cutout frames").exists())
            video = cv2.VideoCapture(str(out))
            self.assertEqual(int(video.get(cv2.CAP_PROP_FRAME_COUNT)), FRAMES)
            video.release()
        else:
            self.assertTrue(Path(result).is_dir())  # PNG frames when ffmpeg is missing
        prior = self.root / "walk cutout frames"
        prior.mkdir(exist_ok=True)
        sentinel = prior / "keep.png"
        sentinel.write_bytes(b"existing")
        before = out.read_bytes() if ffmpeg else None
        repeated = w.cut_out_video(str(self.video), box, out)
        self.assertNotEqual(result, repeated)
        self.assertTrue(repeated.exists())
        self.assertEqual(sentinel.read_bytes(), b"existing")
        if ffmpeg:
            self.assertEqual(before, out.read_bytes())
        self.assertFalse(list(self.root.glob("patti-cut-*")))
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()
        shiboken6.delete(w)


if __name__ == "__main__":
    unittest.main(verbosity=2)
