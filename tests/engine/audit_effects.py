#!/usr/bin/env python3
"""Effect audit for the Effects panel (owner request 2026-12-09: "work on the
other effects").

For every video filter the app lists (app/src/qml/filters/*/meta*.qml,
type Filter, not hidden, not deprecated, not audio):

* is its MLT service in the bundled MLT?
* does a render with the defaults the app's own panel sets on a new filter
  (literal values in `filter.set(...)` inside its ui*.qml) succeed?
* does frame 30 differ from the unfiltered frame?

It prints one line per effect (OK / NO-CHANGE / ERROR / MISSING) and writes
JSON to --out. NO-CHANGE is not always a bug (a 0 % blur is fine), it is a
list to look at. Exit code is 0 unless --strict and an effect is ERROR or
MISSING.
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FILTERS = os.path.join(ROOT, "app", "src", "qml", "filters")
W, H = 480, 270


def prop(text, name):
    m = re.search(r"^\s*%s\s*:\s*(.+?)\s*$" % name, text, re.M)
    return m.group(1) if m else None


def unquote(v):
    if v is None:
        return None
    m = re.match(r"qsTr\('((?:[^'\\]|\\.)*)'", v)
    if m:
        return m.group(1)
    m = re.match(r"'([^']*)'|\"([^\"]*)\"", v)
    if m:
        return m.group(1) if m.group(1) is not None else m.group(2)
    return v


def new_filter_defaults(ui_path):
    """Literal values the panel sets when the filter is new."""
    if not ui_path or not os.path.exists(ui_path):
        return {}
    text = open(ui_path, encoding="utf-8").read()
    i = text.find("isNew")
    block = text[i:i + 4000] if i >= 0 else ""
    result = {}
    for m in re.finditer(r"filter\.set\(\s*['\"]([\w.:]+)['\"]\s*,\s*([^)]+?)\s*\)", block):
        key, value = m.group(1), m.group(2).strip()
        if key == "disable":
            continue  # set by some panels for a preview step, not a default
        if re.fullmatch(r"-?\d+(\.\d+)?", value):
            result.setdefault(key, value)
        elif re.fullmatch(r"'[^']*'|\"[^\"]*\"", value):
            result.setdefault(key, value[1:-1])
        elif value in ("true", "false"):
            result.setdefault(key, "1" if value == "true" else "0")
    return result


def load_effects():
    effects = []
    for meta in sorted(glob.glob(os.path.join(FILTERS, "*", "meta*.qml"))):
        text = open(meta, encoding="utf-8").read()
        if "Metadata.Filter" not in (prop(text, "type") or ""):
            continue
        if re.search(r"isHidden\s*:\s*true|isDeprecated\s*:\s*true|isAudio\s*:\s*true", text):
            continue
        if re.search(r"needsGPU\s*:\s*true", text):
            continue
        service = unquote(prop(text, "mlt_service"))
        if not service:
            continue
        qml = unquote(prop(text, "qml"))
        ui = os.path.join(os.path.dirname(meta), qml) if qml else None
        effects.append({
            "id": unquote(prop(text, "objectName")) or service,
            "name": unquote(prop(text, "name")) or service,
            "service": service,
            "meta": os.path.relpath(meta, ROOT),
            "defaults": new_filter_defaults(ui),
        })
    return effects


def frame(ffmpeg, png):
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-f", "rawvideo",
                           "-pix_fmt", "rgb24", "-"], check=True, capture_output=True).stdout


def render(melt, src, out, service=None, props=None):
    cmd = [melt, "-silent", "-profile", "atsc_1080p_60", src, "in=30", "out=30"]
    if service:
        cmd += ["-attach", service] + [f"{k}={v}" for k, v in (props or {}).items()]
    cmd += ["-consumer", "avformat:" + out, f"width={W}", f"height={H}"]
    return subprocess.run(cmd, capture_output=True, text=True, timeout=120)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    ap.add_argument("--out")
    ap.add_argument("--strict", action="store_true")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-audit-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=s=1920x1080:r=60:d=1", "-c:v", "libx264", "-pix_fmt", "yuv420p", src],
                   check=True)
    base_png = os.path.join(d, "base.png")
    render(a.melt, src, base_png)
    base = frame(a.ffmpeg, base_png)

    q = subprocess.run([a.melt, "-query", "filters"], capture_output=True, text=True)
    available = {line.strip()[2:].strip() for line in (q.stdout + q.stderr).splitlines()
                 if line.strip().startswith("- ")}
    results = []
    for i, fx in enumerate(load_effects()):
        out = os.path.join(d, f"fx{i:03d}.png")
        if fx["service"] not in available:
            status, detail = "MISSING", "service not in bundled MLT"
        else:
            try:
                r = render(a.melt, src, out, fx["service"], fx["defaults"])
                if r.returncode != 0 or not os.path.exists(out):
                    status, detail = "ERROR", (r.stderr or r.stdout).strip().splitlines()[-1:] or ["exit %d" % r.returncode]
                    detail = detail[0][:160]
                else:
                    px = frame(a.ffmpeg, out)
                    diff = sum(abs(x - y) for x, y in zip(px[::5], base[::5])) / max(1, len(px[::5]))
                    status = "OK" if diff > 0.5 else "NO-CHANGE"
                    detail = f"mean diff {diff:.2f}"
            except subprocess.TimeoutExpired:
                status, detail = "ERROR", "timeout"
        fx.update(status=status, detail=detail)
        results.append(fx)
        print(f"{status:9} {fx['name']} [{fx['id']} / {fx['service']}] {detail}", flush=True)
    counts = {s: sum(1 for r in results if r["status"] == s) for s in ("OK", "NO-CHANGE", "ERROR", "MISSING")}
    print("audit:", counts)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=1)
    bad = counts["ERROR"] + counts["MISSING"]
    return 1 if a.strict and bad else 0


if __name__ == "__main__":
    sys.exit(main())
