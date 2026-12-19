#!/usr/bin/env bash
# Build a portable Patti'studio folder from an MSYS2 UCRT64 install.
#
# Layout mirrors the MSYS2 prefix, which is what the MSYS2 MLT and Qt builds
# expect at runtime (MLT is built with NODEPLOY: it looks for ..\lib\mlt and
# ..\share\mlt relative to the executable):
#
#   Pattistudio/
#     Pattistudio.cmd          launcher
#     bin/pattistudio.exe      + every DLL it (transitively) needs, melt.exe, ffmpeg.exe
#     bin/qt.conf              points Qt at ../share/qt6/{plugins,qml}
#     lib/mlt/                 MLT modules
#     lib/frei0r-1/            frei0r effects used by many Shotcut filters
#     share/mlt/               MLT data (profiles, presets, lumas)
#     share/shotcut/           app QML, filter UIs, resources (internal name kept)
#     share/qt6/plugins, qml   Qt runtime
#
# Usage (inside MSYS2 UCRT64 shell):
#   scripts/windows/package-msys2.sh <app-install-prefix> <output-dir>
set -euo pipefail

APP_PREFIX=$(realpath "$1")
OUT=$2
P=${MINGW_PREFIX:?run inside an MSYS2 MINGW/UCRT shell}

rm -rf "$OUT"
mkdir -p "$OUT/bin" "$OUT/lib" "$OUT/share/qt6"

cp -v "$APP_PREFIX/bin/pattistudio.exe" "$OUT/bin/"
# DLLs built with the app (e.g. libCuteLogger.dll)
cp -v "$APP_PREFIX"/bin/*.dll "$OUT/bin/" 2>/dev/null || true
cp -r "$APP_PREFIX/share/shotcut" "$OUT/share/"
for exe in melt.exe ffmpeg.exe ffprobe.exe; do
  [ -f "$P/bin/$exe" ] && cp -v "$P/bin/$exe" "$OUT/bin/"
done

cp -r "$P/lib/mlt" "$OUT/lib/"
cp -r "$P/share/mlt" "$OUT/share/"
[ -d "$P/lib/frei0r-1" ] && cp -r "$P/lib/frei0r-1" "$OUT/lib/"
# MLT OpenCV module (motion tracker) built in CI from the same MLT version.
if [ -n "${OPENCV_MODULE_DIR:-}" ] && ls "$OPENCV_MODULE_DIR"/lib/*.dll >/dev/null 2>&1; then
  cp -v "$OPENCV_MODULE_DIR"/lib/*.dll "$OUT/lib/mlt/"
  mkdir -p "$OUT/share/mlt/opencv"
  cp -v "$OPENCV_MODULE_DIR"/share/opencv/* "$OUT/share/mlt/opencv/" 2>/dev/null || true
fi
# Patti'studio MLT module (Gaming Toolkit filters), installed with the app.
if ls "$APP_PREFIX"/lib/mlt/*.dll >/dev/null 2>&1; then
  cp -v "$APP_PREFIX"/lib/mlt/*.dll "$OUT/lib/mlt/"
fi
if [ -d "$APP_PREFIX/share/mlt/pattistudio" ]; then
  mkdir -p "$OUT/share/mlt/pattistudio"
  cp -v "$APP_PREFIX"/share/mlt/pattistudio/* "$OUT/share/mlt/pattistudio/"
fi
# LADSPA audio plugins: MSYS2's own (if any) plus swh plugins built in CI
# (LADSPA_EXTRA_DIR). MLT looks in <app>/lib/ladspa on Windows.
mkdir -p "$OUT/lib/ladspa"
[ -d "$P/lib/ladspa" ] && cp "$P"/lib/ladspa/*.dll "$OUT/lib/ladspa/" 2>/dev/null || true
if [ -n "${LADSPA_EXTRA_DIR:-}" ] && [ -d "$LADSPA_EXTRA_DIR" ]; then
  cp -v "$LADSPA_EXTRA_DIR"/*.dll "$OUT/lib/ladspa/"
fi
cp -r "$P/share/qt6/plugins" "$OUT/share/qt6/"
cp -r "$P/share/qt6/qml" "$OUT/share/qt6/"
# Trim Qt pieces Patti'studio never loads (keeps the archive smaller).
rm -rf "$OUT/share/qt6/plugins/designer" "$OUT/share/qt6/qml/QtQuick3D" \
       "$OUT/share/qt6/qml/QtWebEngine" "$OUT/share/qt6/qml/QtWebView"

cat > "$OUT/bin/qt.conf" <<'QTCONF'
[Paths]
Prefix = ..
Plugins = share/qt6/plugins
QmlImports = share/qt6/qml
QTCONF

# Collect DLL dependencies of every PE file in the bundle (fixed point).
collect() {
  find "$OUT" -type f \( -iname '*.exe' -o -iname '*.dll' \) -print0 |
    xargs -0 -n 50 ldd 2>/dev/null |
    awk '{print $3}' | grep -i "^$P/bin/" | sort -u || true
}
for _ in 1 2 3 4 5; do
  added=0
  while read -r dll; do
    [ -z "$dll" ] && continue
    base=$(basename "$dll")
    if [ ! -f "$OUT/bin/$base" ]; then cp "$dll" "$OUT/bin/"; added=$((added+1)); fi
  done < <(collect)
  echo "pass: added $added DLLs"
  [ "$added" -eq 0 ] && break
done

cat > "$OUT/Pattistudio.cmd" <<'CMD'
@echo off
start "" "%~dp0bin\pattistudio.exe" %*
CMD

cp "$(dirname "$0")/../../app/COPYING" "$OUT/COPYING.txt"
cat > "$OUT/README.txt" <<'TXT'
Patti'studio - personal video editor (Alpha development build)
Start: double-click Pattistudio.cmd (or bin\pattistudio.exe)
Based on Shotcut (https://www.shotcut.org/) and MLT (https://www.mltframework.org/), GPL-3.0-or-later.
Source code: the Patti'studio repository this build was produced from.
TXT
du -sh "$OUT"
