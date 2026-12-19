#!/usr/bin/env python3
"""Render the ready-made preview clips of the Effects panel.

The panel shows these small animated WebP files when the mouse is over a card
(owner request 2026-12-10: previews must not be rendered on the project video
while browsing). Each preview is the same drawn sample scene with one effect.
Everything here is drawn by this script; no outside pictures are used.

Needs: melt (MLT 7 with frei0r and the qt module), ffmpeg with libwebp_anim,
Python with Pillow. On Linux without a display run it under xvfb-run -a.

    xvfb-run -a python3 scripts/elements/make_previews.py
"""
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from xml.sax.saxutils import escape

from PIL import Image, ImageDraw, ImageFilter, ImageFont
from make_looks import motion_blur_keys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "app" / "elements" / "previews"
SETS = ROOT / "app" / "filter-sets"
W, H, FPS, FRAMES = 384, 216, 24, 48  # 2 s
OUT_W, OUT_H = 256, 144


def file_name(effect_id):
    """Must match EffectsBrowserDock::previewPath()."""
    return re.sub(r"[^A-Za-z0-9._-]", "_", effect_id) + ".webp"


# --- the sample scene -------------------------------------------------------

def font(size):
    for name in ("DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def scene_frame(i):
    t = i / FPS
    img = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(img)
    # Sunset sky.
    top, bottom = (36, 52, 110), (250, 140, 90)
    for y in range(H):
        k = y / H
        d.line([(0, y), (W, y)], fill=tuple(int(a + (b - a) * k) for a, b in zip(top, bottom)))
    # Sun with a soft halo.
    halo = Image.new("L", (W, H), 0)
    ImageDraw.Draw(halo).ellipse([250, 40, 330, 120], fill=170)
    halo = halo.filter(ImageFilter.GaussianBlur(14))
    img.paste((255, 225, 150), (0, 0), halo)
    d.ellipse([268, 58, 312, 102], fill=(255, 238, 190))
    # Hills.
    d.polygon([(0, 150), (70, 118), (150, 142), (230, 112), (320, 140), (384, 124), (384, 216), (0, 216)],
              fill=(58, 40, 86))
    d.polygon([(0, 176), (90, 156), (190, 172), (300, 150), (384, 166), (384, 216), (0, 216)],
              fill=(30, 24, 52))
    # A runner crossing the frame, so speed changes are visible.
    x = -20 + (W + 40) * (t / 2.0)
    y = 160 - abs(math.sin(t * math.pi * 3)) * 26
    d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=(80, 220, 255), outline=(255, 255, 255), width=2)
    # Title.
    f = font(30)
    text = "Patti'studio"
    box = d.textbbox((0, 0), text, font=f)
    tx, ty = (W - (box[2] - box[0])) // 2, 70
    d.text((tx + 2, ty + 2), text, font=f, fill=(0, 0, 0))
    d.text((tx, ty), text, font=f, fill=(255, 255, 255))
    return img


def save_transition_shots():
    """Shots A and B that the panel paints its transition previews with."""
    a = scene_frame(14).resize((OUT_W, OUT_H), Image.LANCZOS)
    h, sat, v = a.convert("HSV").split()
    h = h.point(lambda x: (x + 160) % 256)  # same scene, other colors
    b = Image.merge("HSV", (h, sat, v)).convert("RGB")
    a.save(OUT / "_shot_a.png", optimize=True)
    b.save(OUT / "_shot_b.png", optimize=True)


def make_scene(work):
    frames = work / "scene"
    frames.mkdir()
    for i in range(FRAMES + 2):
        scene_frame(i).save(frames / f"s{i:04d}.png")
    video = work / "scene.mkv"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", str(FPS), "-i", str(frames / "s%04d.png"),
                    "-c:v", "ffv1", str(video)], check=True)
    return video


# --- the effects ------------------------------------------------------------

AFFINE = {"transition.fill": "1", "transition.distort": "0", "transition.valign": "middle",
          "transition.halign": "center", "background": "color:#00000000"}


def rect(zoom, dx=0.0, dy=0.0):
    w = 100.0 * zoom
    o = -(w - 100.0) / 2.0
    return f"{o + dx:.2f}%/{o + dy:.2f}%:{w:.2f}%x{w:.2f}%"


def shake(amp, decay):
    keys = []
    for f in range(0, FRAMES, 2):
        a = amp * (1.0 - f / FRAMES if decay else 1.0)
        jx = math.sin(f * 12.9898 + 78.233) * 43758.5453
        jy = math.sin(f * 12.9898 + 156.466) * 43758.5453
        keys.append(f"{f}={rect(1.0 + amp / 50.0, a * (2 * (jx - math.floor(jx)) - 1), a * (2 * (jy - math.floor(jy)) - 1))}")
    return ";".join(keys)


def pulse():
    keys = []
    for beat in range(0, FRAMES, 12):
        keys += [f"{beat}q={rect(1.14)}", f"{beat + 8}={rect(1)}", f"{beat + 11}={rect(1)}"]
    return ";".join(keys)


def affine(**props):
    p = dict(AFFINE)
    p.update({k.replace("__", "."): v for k, v in props.items()})
    return p


def corners(d):
    # frei0r.c0rners: x and y of the four corners, each (n + 1) / 3.
    c = [(0, 0), (1 - d, d * 0.5), (1 - d, 1 - d * 0.5), (0, 1)]
    return [((x + 1) / 3, (y + 1) / 3) for x, y in c]


def basic3d():
    props = {"8": "0", "11": str(2 / 6), "12": "1", "13": "0.01"}
    keys = [(0, 0.0), (16, 0.22), (32, 0.22), (47, 0.0)]
    for n in range(8):
        props[str(n)] = ";".join(f"{f}={corners(d)[n // 2][n % 2]:.4f}" for f, d in keys)
    return props


# id: (mlt_service, properties)  -- a link service goes in a chain.
FILTERS = {
    "pattistudioPunchZoom": ("affine", affine(transition__rect=f"0h={rect(1)};8={rect(1.2)};30={rect(1.2)};31={rect(1)}")),
    "pattistudioPulseZoom": ("affine", affine(transition__rect=pulse())),
    "pattistudioBeatLoop": ("affine", affine(transition__rect=pulse())),
    "pattistudioBeatSync": ("affine", affine(transition__rect=pulse())),
    "pattistudioZoomOut": ("affine", affine(transition__rect=f"0h={rect(1.3)};14={rect(1)}")),
    "pattistudioSlowZoom": ("affine", affine(transition__rect=f"0={rect(1)};47={rect(1.2)}")),
    "pattistudioShake": ("affine", affine(transition__rect=shake(3.0, False))),
    "pattistudioImpact": ("affine", affine(transition__rect=shake(6.0, True))),
    "pattistudioSpinIn": ("affine", affine(transition__rect=f"0h={rect(0.5)};14={rect(1)}",
                                           transition__fix_rotate_x="0=-180;14=0;47=0")),
    "pattistudioSwing": ("affine", affine(transition__rect=rect(1.12),
                                          transition__fix_rotate_x="0c=4;12c=-4;24c=4;36c=-4;47=4")),
    "pattistudioZoomFocus": ("affine", affine(transition__rect="0=0%/0%:100%x100%;10~=-40%/-10%:160%x160%;"
                                                              "38=-40%/-10%:160%x160%;47~=0%/0%:100%x100%")),
    "pattistudioFlashIn": ("brightness", {"level": "0e=3.5;14=1"}),
    "pattistudioFlashOut": ("brightness", {"level": "0=1;30d=1;47=3.5"}),
    "pattistudioBlurIn": ("avfilter.gblur", motion_blur_keys(0.6, 0, 16, False)),
    "pattistudioBlurOut": ("avfilter.gblur", motion_blur_keys(0.6, 30, 17, True)),
    # Atmosphere filters (Patti'studio MLT module).
    "pattistudioFogDrift": ("pattistudio_fogdrift", {"amount": "0.75", "top": "0.3", "speed": "1.5"}),
    "pattistudioParticles": ("pattistudio_particles", {"size": "5", "count": "160", "speed": "1.5"}),
    "pattistudioColorLight": ("pattistudio_colorlight", {"x": "0.3", "y": "0.55", "intensity": "0.7",
                                                          "flicker": "0.5", "color": "#ffa855f7"}),
    "pattistudioSideFade": ("pattistudio_sidefade", {"darkness": "0.92"}),
    "pattistudioRuneCircle": ("pattistudio_runecircle", {"size": "0.8", "glow": "0.7", "opacity": "0.9",
                                                          "speed": "30"}),
    "pattistudioBars": ("qtcrop", {"rect": "0h=0 0 100% 100%;12=0 12% 100% 76%", "color": "#ff000000", "radius": "0"}),
    "pattistudioSpeedRamp": ("link:timeremap", {"map": "00:00:00.000=0;00:00:00.600=0.6;00:00:01.200=0.85;"
                                                       "00:00:01.500=1.5;00:00:02.000=2", "image_mode": "nearest"}),
    "pattistudioFreezeReplay": ("link:timeremap", {"map": "00:00:00.000=0;00:00:00.700=0.7;00:00:01.200=0.7;"
                                                          "00:00:02.000=1.1", "image_mode": "nearest"}),
    "pattistudioHitStop": ("link:timeremap", {"map": "00:00:00.000=0;00:00:00.833=0.833;00:00:01.083=0.833;"
                                                     "00:00:02.000=1.75", "image_mode": "nearest"}),
    "crop": ("crop", {"top": "30", "bottom": "30", "left": "0", "right": "0", "center": "0", "use_profile": "1"}),
    "basic3d": ("frei0r.c0rners", basic3d()),
    "frei0r.glitch0r": ("frei0r.glitch0r", {}),
    "frei0r.rgbsplit0r": ("frei0r.rgbsplit0r", {"0": "0.56", "1": "0.47"}),
    "frei0r.glow": ("frei0r.glow", {"0": "0.6"}),
    "pattistudio_glow": ("pattistudio_glow", {"0": "0.6"}),
    "vignette": ("vignette", {}),
    "oldfilm": ("oldfilm", {}),
    "grain": ("grain", {"noise": "60"}),
    "frei0r.saturat0r": ("frei0r.saturat0r", {"0": "0.35"}),
    "sepia": ("sepia", {}),
    "frei0r.pixeliz0r": ("frei0r.pixeliz0r", {"0": "0.03", "1": "0.05"}),
    "frei0r.cartoon": ("frei0r.cartoon", {}),
    "charcoal": ("charcoal", {}),
    "invert": ("invert", {}),
}


def filter_xml(service, props):
    body = "".join(f'<property name="{escape(k)}">{escape(v)}</property>' for k, v in props.items())
    # in/out as in the app: without them MLT reads the animation wrongly
    # after its last key.
    return f'<filter mlt_service="{escape(service)}" in="0" out="{FRAMES - 1}">{body}</filter>'


def set_filters_xml(path):
    xml = path.read_text(encoding="utf-8")
    filters = re.findall(r"<filter[ >].*?</filter>", xml, re.S)
    if not HAS_CAMERASHAKE:
        # Some melt builds lack frei0r.camerashake: show the same idea with
        # the panel's own shake.
        filters = [f if "frei0r.camerashake" not in f else filter_xml(*FILTERS["pattistudioShake"])
                   for f in filters]
    filters = re.sub(r' (in|out)="[^"]*"', "", "".join(filters))
    return filters.replace("<filter ", f'<filter in="0" out="{FRAMES - 1}" ')


HAS_CAMERASHAKE = subprocess.run(["melt", "-query", "filter=frei0r.camerashake"], capture_output=True,
                                 text=True).stdout.count("identifier: frei0r.camerashake") > 0


def clip_xml(video, filters="", link=None):
    resource = f'<property name="resource">{escape(str(video))}</property>'
    if link:
        service, props = link
        body = "".join(f'<property name="{escape(k)}">{escape(v)}</property>' for k, v in props.items())
        return (f'<chain id="c" out="{FRAMES - 1}">{resource}'
                f'<link><property name="mlt_service">{service}</property>{body}</link>{filters}</chain>')
    return f'<producer id="c" in="0" out="{FRAMES - 1}">{resource}{filters}</producer>'


def sample_logo(work):
    """A made-up round badge standing in for the user's logo."""
    from PIL import Image, ImageDraw
    path = work / "logo.png"
    if not path.exists():
        im = Image.new("RGBA", (400, 400), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.ellipse((40, 40, 360, 360), fill=(36, 200, 120, 255), outline=(255, 255, 255, 255), width=18)
        d.text((200, 200), "P", font=font(190), fill=(255, 255, 255, 255), anchor="mm")
        im.save(path)
    return path


def logo_clips(video, filters, work):
    """Logo animations play on a logo above the video, as in the app."""
    logo = sample_logo(work)
    return (f'<producer id="bg" in="0" out="{FRAMES - 1}"><property name="resource">{escape(str(video))}'
            f'</property></producer>'
            f'<producer id="c" in="0" out="{FRAMES - 1}"><property name="resource">{escape(str(logo))}'
            f'</property><property name="mlt_service">qimage</property>{filters}</producer>'
            f'<playlist id="p0"><entry producer="bg" in="0" out="{FRAMES - 1}"/></playlist>'
            f'<playlist id="p1"><entry producer="c" in="0" out="{FRAMES - 1}"/></playlist>'
            f'<tractor id="p" in="0" out="{FRAMES - 1}"><multitrack><track producer="p0"/>'
            f'<track producer="p1"/></multitrack><transition><property name="a_track">0</property>'
            f'<property name="b_track">1</property><property name="mlt_service">qtblend</property>'
            f'</transition></tractor>')


def render(effect_id, clip, work):
    d = work / re.sub(r"[^A-Za-z0-9]", "_", effect_id)
    d.mkdir()
    playlist = ("" if "<tractor" in clip else
                f'<playlist id="p"><entry producer="c" in="0" out="{FRAMES - 1}"/></playlist>')
    doc = (f'<mlt><profile width="{W}" height="{H}" frame_rate_num="{FPS}" frame_rate_den="1" '
           f'sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" '
           f'progressive="1" colorspace="709"/>{clip}{playlist}</mlt>')
    (d / "p.mlt").write_text(doc, encoding="utf-8")
    subprocess.run(["melt", "-silent", str(d / "p.mlt"), "-consumer", f"avformat:{d}/f%04d.png",
                    "vcodec=png", "terminate_on_pause=1"], check=True, timeout=120,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not (d / "f0001.png").exists():
        raise RuntimeError("no frames")
    out = OUT / file_name(effect_id)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", str(FPS), "-i", f"{d}/f%04d.png",
                    "-vf", f"scale={OUT_W}:{OUT_H}:flags=lanczos", "-c:v", "libwebp_anim", "-lossless", "0",
                    "-quality", "30" if effect_id == "grain" else "62", "-compression_level", "6", "-loop", "0", str(out)], check=True)
    return out


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    only = set(sys.argv[1:])
    work = Path(tempfile.mkdtemp(prefix="pattistudio-previews-"))
    try:
        if not only:
            save_transition_shots()
        video = make_scene(work)
        jobs = []
        # The entrance and exit curves live in PresetUi.qml. Sample them directly
        # with the same Node runtime as the timeline tests, without duplicating math.
        if not only or any(name.startswith(("pattistudioGlide", "pattistudioSnap", "pattistudioRecoil")) for name in only):
            script = Path(__file__).with_name("cinematic_keys.cjs")
            curves = json.loads(subprocess.check_output(["node", str(script)]))
            for effect_id, keys in curves.items():
                jobs.append((effect_id, clip_xml(video, filter_xml("qtblend", {"rect": keys}))))
        for effect_id, (service, props) in FILTERS.items():
            if service.startswith("link:"):
                jobs.append((effect_id, clip_xml(video, link=(service[5:], props))))
            else:
                jobs.append((effect_id, clip_xml(video, filter_xml(service, props))))
        for path in sorted(SETS.glob("Patti'studio *")):
            if " Voice " in path.name:
                continue  # sound only
            if path.name.startswith("Patti'studio Logo "):
                jobs.append((path.name, logo_clips(video, set_filters_xml(path), work)))
            else:
                jobs.append((path.name, clip_xml(video, set_filters_xml(path))))
        failed = []
        for effect_id, clip in jobs:
            if only and effect_id not in only:
                continue
            try:
                out = render(effect_id, clip, work)
                print(f"{out.stat().st_size // 1024:4d} KB  {effect_id}")
            except Exception as e:  # keep going, report at the end
                failed.append(f"{effect_id}: {e}")
        for line in failed:
            print("FAILED", line)
        return 1 if failed else 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
