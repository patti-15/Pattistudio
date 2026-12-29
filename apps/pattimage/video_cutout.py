"""Cut a moving character out of a video (owner request 2026-12-16: remove
the background of moving characters in the simplest way, with a mask).

The user draws a box around the character on the first frame. Every frame:
an OpenCV tracker follows the box, GrabCut separates the character inside it
(seeded with the previous frame's mask, so the cut stays steady), and the
result is written as a transparent PNG. ffmpeg then packs the PNGs into a
QuickTime Animation (.mov with alpha) that Patti'studio opens like any clip.
Everything runs on this computer.
"""

from bisect import bisect_right
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import cv2
import numpy as np


def _grabcut(frame, box, previous=None, scale_to=360, iterations=2):
    """L mask (uint8 0/255) of the subject in `box` (x, y, w, h) of `frame` (BGR).

    Works on a window around the box only (faster than the whole frame, and
    sharper on big videos), with a ring of known background around it."""
    h, w = frame.shape[:2]
    out = np.zeros((h, w), np.uint8)
    x, y, bw, bh = box
    if bw < 4 or bh < 4:
        return out
    pad_x, pad_y = max(8, round(bw * 0.35)), max(8, round(bh * 0.25))
    cx0, cy0 = max(0, x - pad_x), max(0, y - pad_y)
    cx1, cy1 = min(w, x + bw + pad_x), min(h, y + bh + pad_y)
    if cx1 - cx0 < 8 or cy1 - cy0 < 8:
        return out
    crop = frame[cy0:cy1, cx0:cx1]
    ch, cw = crop.shape[:2]
    k = min(1.0, scale_to / max(cw, ch))
    small = cv2.resize(crop, (max(8, round(cw * k)), max(8, round(ch * k))),
                       interpolation=cv2.INTER_AREA) if k < 1 else crop
    sh, sw = small.shape[:2]
    bx0, by0 = max(0, round((x - cx0) * k)), max(0, round((y - cy0) * k))
    bx1, by1 = min(sw, round((x + bw - cx0) * k)), min(sh, round((y + bh - cy0) * k))
    if bx1 - bx0 < 4 or by1 - by0 < 4:
        return out
    mask = np.full((sh, sw), cv2.GC_BGD, np.uint8)
    mask[by0:by1, bx0:bx1] = cv2.GC_PR_FGD
    if previous is not None:
        prev = previous[cy0:cy1, cx0:cx1]
        prev = (cv2.resize(prev, (sw, sh), interpolation=cv2.INTER_NEAREST) if k < 1 else prev) > 127
        inside = np.zeros_like(prev)
        inside[by0:by1, bx0:bx1] = True
        # Last frame's subject (eroded) is surely subject; well outside it,
        # probably background.
        sure = cv2.erode(prev.astype(np.uint8), np.ones((5, 5), np.uint8)) > 0
        far = cv2.dilate(prev.astype(np.uint8), np.ones((15, 15), np.uint8)) == 0
        mask[inside & far] = cv2.GC_PR_BGD
        mask[inside & sure] = cv2.GC_FGD
    bgd, fgd = np.zeros((1, 65), np.float64), np.zeros((1, 65), np.float64)
    try:
        cv2.grabCut(small, mask, None, bgd, fgd, iterations, cv2.GC_INIT_WITH_MASK)
    except cv2.error:
        return out
    keep = np.where((mask == cv2.GC_FGD) | (mask == cv2.GC_PR_FGD), 255, 0).astype(np.uint8)
    count, labels, stats, _ = cv2.connectedComponentsWithStats(keep, 8)
    if count > 2:
        areas = stats[1:, cv2.CC_STAT_AREA]
        big = 1 + np.nonzero(areas >= max(areas.max() * 0.05, 4))[0]
        keep = np.where(np.isin(labels, big), 255, 0).astype(np.uint8)
    out[cy0:cy1, cx0:cx1] = cv2.resize(keep, (cw, ch), interpolation=cv2.INTER_LINEAR) if k < 1 else keep
    return out


def _short_path(path):
    """Windows: the 8.3 short name of a path with non-ASCII letters (OpenCV's
    file functions take ANSI paths, so "müzik" folders fail otherwise)."""
    import ctypes

    buffer = ctypes.create_unicode_buffer(1024)
    if ctypes.windll.kernel32.GetShortPathNameW(str(path), buffer, 1024):  # type: ignore[attr-defined]
        return buffer.value
    return None


def open_video(path):
    """cv2.VideoCapture that also opens paths with Turkish (non-ASCII) letters."""
    video = cv2.VideoCapture(str(path))
    if video.isOpened() or str(path).isascii() or sys.platform != "win32":
        return video
    short = _short_path(path)
    return cv2.VideoCapture(short) if short else video


def write_png(path, image):
    """cv2.imwrite that works in any folder (it fails silently on non-ASCII
    paths on Windows): encode in memory, write with Python."""
    ok, data = cv2.imencode(".png", image)
    if not ok:
        raise OSError(f"Cannot encode {Path(path).name}")
    Path(path).write_bytes(data.tobytes())


def first_frame(path):
    video = open_video(path)
    try:
        ok, frame = video.read()
    finally:
        video.release()
    if not ok:
        raise ValueError(f"Cannot read the video {Path(path).name}.")
    return frame


AURAS = ("None", "Electric Blue", "Empatti Green", "Death Knight Purple", "Legendary Gold",
         "Fire", "Blue Fire", "Green Fire", "Purple Fire")


def _aura(rgba, color, index):
    """Lightning or flames round the cut-out character (they move with them)."""
    from PIL import Image

    from .animated_fx import FIRE_PALETTES, electric_frames, fire_frames

    image = Image.fromarray(cv2.cvtColor(rgba, cv2.COLOR_BGRA2RGBA))
    box = image.getchannel("A").getbbox()
    if box is None:
        return rgba
    size = max(box[2] - box[0], box[3] - box[1])
    try:
        if color in FIRE_PALETTES:
            out = next(fire_frames(image, 24, color, seed=5, margins=max(8, size // 4),
                                   start=index % 24, count=1))
        else:
            out = next(electric_frames(image, 24, color, 1.0, seed=5, pad=0, start=index % 24,
                                       scale=size))
    except ValueError:
        return rgba
    return cv2.cvtColor(np.asarray(out), cv2.COLOR_RGBA2BGRA)


def _edge(alpha, feather, margin):
    """Refine only the displayed matte, never feed the expansion back into tracking."""
    if margin:
        radius = abs(margin)
        kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * radius + 1,) * 2)
        alpha = (cv2.dilate if margin > 0 else cv2.erode)(alpha, kernel)
    if feather:
        alpha = cv2.GaussianBlur(alpha, (0, 0), feather)
    return np.clip(alpha, 0, 255).astype(np.uint8)


def _shift(mask, dx, dy):
    """Integer translation with zero padding. No interpolation of alpha or class labels."""
    h, w = mask.shape
    moved = np.zeros_like(mask)
    if abs(dx) < w and abs(dy) < h:
        x, y = max(0, -dx), max(0, -dy)
        src = mask[y:min(h, h - dy), x:min(w, w - dx)]
        moved[y + dy:y + dy + src.shape[0], x + dx:x + dx + src.shape[1]] = src
    return moved


def _guided_box(frame, anchors, times):
    """Linearly follow manually drawn boxes, holding the last one."""
    right = bisect_right(times, frame)
    left_time = times[right - 1]
    a = anchors[left_time]
    if right == len(times) or left_time == frame:
        return a
    b = anchors[times[right]]
    t = (frame - left_time) / (times[right] - left_time)
    return tuple(int(v + (u - v) * t + .5) for v, u in zip(a, b))


def cut_out(path, box, folder, progress=None, max_frames=None, aura="None", start=0.0, keys=None,
            quality="balanced", feather=1.2, margin=0, guided=False):
    """Write `folder`/frames/00001.png ... (RGBA) for every frame of `path`
    from `start` seconds, with the subject inside `box` (x, y, w, h on that
    first frame) kept.
    `keys` ({frame index from `start`: box}) puts the box back on the
    character on later frames: the tracker starts again there (crowded
    fights, where it can slide onto someone else).
    `progress(done, total)` may return False to cancel. Returns (frames
    folder, fps, frame count)."""
    if quality not in ("fast", "balanced", "detail") or not 0 <= feather <= 6 or not -6 <= margin <= 6:
        raise ValueError("Invalid cut-out settings.")
    scale, iterations = {"fast": (240, 1), "balanced": (360, 2), "detail": (640, 4)}[quality]
    folder = Path(folder)
    frames = folder / "frames"
    frames.mkdir(parents=True, exist_ok=True)
    if any(frames.glob("*.png")):
        frames = Path(tempfile.mkdtemp(prefix="frames-", dir=folder))
    video = open_video(path)
    if not video.isOpened():
        raise ValueError(f"Cannot read the video {Path(path).name}.")
    fps = video.get(cv2.CAP_PROP_FPS) or 30.0
    total = int(video.get(cv2.CAP_PROP_FRAME_COUNT)) or 0
    if start > 0:
        video.set(cv2.CAP_PROP_POS_MSEC, start * 1000)
        total = max(0, total - round(start * fps))
    if max_frames:
        total = min(total or max_frames, max_frames)
    tracker = None
    anchors = {0: box, **(keys or {})}
    times = sorted(anchors)
    previous, count, smooth = None, 0, None
    box = tuple(int(v) for v in box)
    last = box
    step = 2 if quality == "fast" or (quality == "balanced" and fps > 40) else 1
    try:
        while not max_frames or count < max_frames:
            ok, frame = video.read()
            if not ok:
                break
            if count and keys and count in keys:
                box = tuple(int(v) for v in keys[count])
                previous, smooth, last = None, None, box
            if count == 0 or previous is None:
                x, y, w, h = box
                fh, fw = frame.shape[:2]
                if x < 0 or y < 0 or w < 4 or h < 4 or x + w > fw or y + h > fh:
                    raise ValueError(f"Draw a box inside the video on frame {count}.")
                if not guided and max_frames != 1:
                    tracker = cv2.TrackerMIL_create()
                    tracker.init(frame, box)
            elif guided:
                box = _guided_box(count, anchors, times)
            else:
                found, moved = tracker.update(frame)
                if found:
                    box = tuple(int(v) for v in moved)
            if previous is not None and box != last:
                # Move last frame's mask (and its smoothing) with the character.
                if box[2:] == last[2:]:
                    dx, dy = box[0] - last[0], box[1] - last[1]
                    previous = _shift(previous, dx, dy)
                    smooth = _shift(smooth, dx, dy)
                else:
                    sx, sy = box[2] / last[2], box[3] / last[3]
                    matrix = np.float32([[sx, 0, box[0] - sx * last[0]],
                                         [0, sy, box[1] - sy * last[1]]])
                    size = (previous.shape[1], previous.shape[0])
                    previous = cv2.warpAffine(previous, matrix, size)
                    smooth = cv2.warpAffine(smooth, matrix, size)
            last = box
            # A margin around the tracked box: arms and weapons stick out.
            x, y, w, h = box
            mx, my = round(w * 0.15), round(h * 0.1)
            if previous is None or count % step == 0:
                mask = _grabcut(frame, (x - mx, y - my, w + 2 * mx, h + 2 * my),
                                previous, scale, iterations)
                if previous is None and not mask.any():
                    raise ValueError(f"No subject detected on frame {count}. Draw a tighter box.")
            else:
                # 50/60 fps: the in-between frame reuses the mask moved with
                # the character (it hardly changes in 1/60 s; half the work).
                mask = previous
            # Steadier edges: a little of the last frame's mask. Only the
            # area round the character is worked on (the rest stays clear).
            fh, fw = frame.shape[:2]
            ry0, ry1 = max(0, y - h), min(fh, y + 2 * h)
            rx0, rx1 = max(0, x - w), min(fw, x + 2 * w)
            soft = mask[ry0:ry1, rx0:rx1].astype(np.float32)
            if smooth is None:
                smooth = np.zeros((fh, fw), np.float32)
                smooth[ry0:ry1, rx0:rx1] = soft
            else:
                region = soft * 0.7 + smooth[ry0:ry1, rx0:rx1] * 0.3
                smooth = np.zeros((fh, fw), np.float32)
                smooth[ry0:ry1, rx0:rx1] = region
            alpha = np.zeros((fh, fw), np.uint8)
            if ry1 > ry0 and rx1 > rx0:
                alpha[ry0:ry1, rx0:rx1] = _edge(smooth[ry0:ry1, rx0:rx1], feather, margin)
                if previous is None and not alpha.any():
                    raise ValueError("The edge setting removed the subject. Increase the margin.")
            previous = mask
            rgba = np.dstack([frame, alpha])
            if aura and aura != "None":
                rgba = _aura(rgba, aura, count)
            count += 1
            # Clear the colour where the frame is fully transparent: the PNG
            # (and the packed video) is then ~50x smaller and ~5x faster to write.
            rgba[rgba[:, :, 3] == 0] = 0
            write_png(frames / f"{count:05d}.png", rgba)
            if progress and progress(count, total) is False:
                raise InterruptedError("Cancelled")
    finally:
        video.release()
    if not count:
        raise ValueError("The video has no frames.")
    return frames, fps, count


def pack(frames, fps, out, ffmpeg):
    """PNG frames -> QuickTime Animation .mov with alpha (Patti'studio reads it)."""
    if not ffmpeg or not Path(ffmpeg).is_file():
        raise FileNotFoundError("ffmpeg was not found")
    cmd = [str(ffmpeg), "-y", "-loglevel", "error", "-framerate", f"{fps:g}",
           "-i", str(Path(frames) / "%05d.png"), "-c:v", "qtrle", "-pix_fmt", "argb", str(out)]
    subprocess.run(cmd, check=True, timeout=3600, stdin=subprocess.DEVNULL,
                   capture_output=True)
    return Path(out)


def find_ffmpeg(root):
    """ffmpeg next to Patti'studio (bin/ffmpeg.exe), else on PATH."""
    for candidate in (Path(root).parent / "bin" / "ffmpeg.exe", Path(root).parent / "bin" / "ffmpeg"):
        if candidate.is_file():
            return candidate
    found = shutil.which("ffmpeg")
    return Path(found) if found else None


def parse_boxes(text):
    """"x,y,w,h" (one box on the first frame), or "0:x,y,w,h;90:x,y,w,h"
    (a box on frame 0 and another on frame 90). Returns (first box, {frame:
    box} for the later ones)."""
    boxes = {}
    for part in text.split(";"):
        part = part.strip()
        if not part:
            continue
        frame, _, numbers = part.rpartition(":")
        values = tuple(int(float(v)) for v in numbers.split(","))
        if len(values) != 4:
            raise ValueError(f"Not a box: {part}")
        boxes[int(frame) if frame else 0] = values
    if 0 not in boxes:
        raise ValueError("A box is needed on the first frame.")
    first = boxes.pop(0)
    return first, boxes


def run_job(argv, out=None):
    """Patti'studio's "Cut out moving character" runs this in Pattimage.exe
    without a window: video boxes start_seconds seconds out.mov aura, where
    boxes is "x,y,w,h" or "0:x,y,w,h;90:x,y,w,h" (see parse_boxes).
    Optional arguments: quality, feather, margin and tracking mode.
    A .png target requests a one-frame mask preview.
    Writes "progress done total" lines and then "done <path>" or
    "error <message>" to <out.mov>.progress (a windowed app has no reliable
    console) and returns the exit code."""
    if len(argv) not in (6, 9, 10):
        return 2
    target = Path(argv[4])
    if out is not None:
        return _job(argv, out)
    with open(target.with_name(target.name + ".progress"), "w", encoding="utf-8") as log:
        return _job(argv, log)


def _job(argv, log):
    path, box, start, seconds, target, aura = argv[:6]
    target = Path(target)

    def say(line):
        log.write(line + "\n")
        log.flush()

    try:
        quality, feather, margin = argv[6:9] if len(argv) >= 9 else ("balanced", 1.2, 0)
        guided = len(argv) == 10 and argv[9] == "guided"
        preview = target.suffix.lower() == ".png"
        if target.exists():
            raise ValueError("The output already exists. Choose another name.")
        box, keys = parse_boxes(box)
        start, seconds = float(start), float(seconds)
        video = open_video(path)
        fps = video.get(cv2.CAP_PROP_FPS) or 30.0
        video.release()
        wanted = max(1, round(seconds * fps)) if seconds > 0 else None

        cancel = target.with_suffix(target.suffix + ".cancel")

        def step(done, total):
            say(f"progress {done} {wanted or total}")
            return not cancel.exists()

        with tempfile.TemporaryDirectory(prefix="patti-cut-", dir=target.parent) as work:
            frames, fps, _count = cut_out(path, box, work, step, 1 if preview else wanted,
                                          aura, start, keys, quality, float(feather), int(margin), guided)
            if preview:
                packed = frames / "00001.png"
            else:
                ffmpeg = find_ffmpeg(_root())
                if not ffmpeg:
                    raise FileNotFoundError("ffmpeg was not found next to Patti'studio")
                packed = pack(frames, fps, Path(work) / "clip.mov", ffmpeg)
            if cancel.exists():
                raise InterruptedError("Cancelled")
            result = packed.rename(target)
    except (OSError, ValueError, RuntimeError, cv2.error, subprocess.SubprocessError) as exc:
        say(f"error {exc}")
        return 1
    say(f"done {result}")
    return 0


def _root():
    import shared

    return shared.ROOT
