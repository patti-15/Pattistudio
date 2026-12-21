"""YouTube single-video jobs. Never overwrite an existing user file."""
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

from yt_dlp import YoutubeDL


def canonical(url):
    raw = url.strip()
    u = urlsplit(raw if "://" in raw else "https://" + raw)
    parts = u.path.strip("/").split("/")
    key = ""
    if u.hostname in ("youtu.be", "www.youtu.be"):
        key = parts[0]
    elif u.hostname in ("youtube.com", "www.youtube.com", "music.youtube.com", "m.youtube.com"):
        if parts == ["watch"]:
            key = parse_qs(u.query).get("v", [""])[0]
        elif parts[0] in ("live", "shorts", "embed") and len(parts) == 2:
            key = parts[1]
    if u.scheme not in ("https", "http") or not re.fullmatch(r"[\w-]{11}", key, re.ASCII):
        raise ValueError("Paste a YouTube video or Shorts link.")
    return "https://www.youtube.com/watch?v=" + key


def tools():
    exe = Path(sys.executable)
    deno = Path(getattr(sys, "_MEIPASS", exe.parent)) / "deno.exe"
    locations = [exe.parent.parent / "bin",
                 Path(os.getenv("LOCALAPPDATA", "")) / "Programs/Pattistudio/bin",
                 Path.home() / "AppData/Local/Programs/Pattistudio/bin"]
    if path := shutil.which("ffmpeg"):
        locations.append(Path(path).parent)
    ff = next((p for p in locations if all((p / f).is_file() for f in ("ffmpeg.exe", "ffprobe.exe"))), None)
    return deno, ff


def streams(info):
    video, audio = {}, []
    for f in info.get("formats", []):
        if f.get("has_drm") or f.get("protocol") not in ("http", "https", "m3u8_native"):
            continue
        sound = f.get("acodec") not in (None, "none")
        if f.get("vcodec") in (None, "none"):
            if sound:
                audio.append(f)
        elif f.get("height"):
            size = min(f["height"], f.get("width") or f["height"])
            if sound or f.get("ext") in ("mp4", "webm"):
                video.setdefault(size, []).append(f)
    if not audio:
        video = {k: [f for f in v if f.get("acodec") not in (None, "none")] for k, v in video.items()}
    return {k: v for k, v in video.items() if v}, audio


def selection(info, quality):
    video, audio = streams(info)
    choices = video.get(quality, [])
    if not choices:
        raise ValueError("Resolution no longer available. Analyze the link again.")
    # Prefer H.264 with AAC for editor compatibility. Formats are worst to best.
    v = max(reversed(choices), key=lambda f: (f.get("fps") or 0, f["vcodec"].startswith("avc"), f["ext"] == "mp4"))
    if v.get("acodec") not in ("none", None):
        return v["format_id"]
    a = max(reversed(audio), key=lambda f: f["ext"] == "m4a")
    return v["format_id"] + "+" + a["format_id"]


def publish(source, folder, title):
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", title)[:100].strip(" .") or "Video"
    if re.fullmatch(r"(CON|PRN|AUX|NUL|COM\d|LPT\d)(\..*)?", name, re.I):
        name = "_" + name
    for i in range(1, 10001):
        target = folder / (name + (f" ({i})" if i > 1 else "") + source.suffix)
        try:
            if os.name == "nt":
                source.rename(target)
            else:
                os.link(source, target)
            return target
        except FileExistsError:
            continue
    raise FileExistsError("Choose a different destination.")


def run(url, request, notify, check):
    url = canonical(url)
    deno, ff = tools()
    opts = dict(noplaylist=True, quiet=True, no_warnings=True, cachedir=False, noprogress=True,
                socket_timeout=15, retries=2, extractor_retries=1, color="never",
                js_runtimes={"deno": {"path": str(deno)}})
    if ff:
        opts["ffmpeg_location"] = str(ff)
    if not request:
        with YoutubeDL(opts) as dl:
            info = dl.extract_info(url, download=False)
        check()
        if info.get("live_status") in ("is_live", "is_upcoming", "post_live"):
            raise ValueError("Wait until the recording is available.")
        video, audio = streams(info)
        if not video and not audio:
            raise ValueError("No supported streams available.")
        return info["title"], int(info.get("duration") or 0), {
            k: max(f.get("fps") or 0 for f in video[k]) for k in sorted(video, reverse=True)}

    if not ff:
        raise ValueError("FFmpeg and FFprobe are missing. Install Patti’studio or add both to PATH.")
    folder, kind, quality = request
    folder.mkdir(parents=True, exist_ok=True)

    def progress(d):
        check()
        total = d.get("total_bytes") or d.get("total_bytes_estimate")
        pct = int(100 * d.get("downloaded_bytes", 0) / total) if total else -1
        speed = (d.get("speed") or 0) / 1048576
        stream = "audio" if d.get("info_dict", {}).get("vcodec") == "none" else "video"
        notify(f"Downloading {stream}   •   {speed:.1f} MB/s", pct)

    def processing(d):
        check()
        notify("Preparing " + kind.upper() + "…", -1)

    with tempfile.TemporaryDirectory(prefix=".patti-", dir=folder) as temp:
        opts.update(outtmpl=str(Path(temp.replace("%", "%%")) / "media.%(ext)s"),
                    progress_hooks=[progress], postprocessor_hooks=[processing])
        if kind == "mp3":
            opts.update(format="bestaudio/best", postprocessors=[
                dict(key="FFmpegExtractAudio", preferredcodec="mp3", preferredquality=str(quality))])
        else:
            opts.update(merge_output_format="mp4", postprocessors=[
                dict(key="FFmpegVideoRemuxer", preferedformat="mp4")])
        with YoutubeDL(opts) as dl:
            info = dl.extract_info(url, download=False, process=False)
            check()
            if info.get("is_live") or info.get("_type", "video") != "video":
                raise ValueError("Only individual recorded videos are supported.")
            if kind == "mp4":
                def choose(context):
                    return dl.build_format_selector(selection(context, quality))(context)
                dl.format_selector = choose
            dl.process_ie_result(info, download=True)
        check()
        output = Path(temp) / ("media." + kind)
        if not output.is_file() or not output.stat().st_size:
            raise ValueError("Conversion did not produce a file.")
        return publish(output, folder, info["title"])
