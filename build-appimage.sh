#!/usr/bin/env bash
# Builds Lemonyde and packages it as a single portable .AppImage that your
# friends can download and just double-click / `chmod +x && ./run` — no
# Qt dev headers, CMake, or `cmake --build` needed on their end.
#
# Run this ONCE on your own machine (with the build deps from install.sh
# already installed). It downloads linuxdeploy + appimagetool from their
# official GitHub releases the first time you run it, then reuses them.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOOLS_DIR="${ROOT}/.appimage-tools"
APPDIR="${ROOT}/.appimage-AppDir"
DESKTOP_SRC="${ROOT}/AppDir/lemonyde.desktop"
BUILD_DIR="${ROOT}/build"
ARCH="$(uname -m)"

c_green() { printf '\033[1;32m%s\033[0m\n' "$1"; }
c_yellow() { printf '\033[1;33m%s\033[0m\n' "$1"; }
c_red() { printf '\033[1;31m%s\033[0m\n' "$1"; }

echo "🍋 Packaging Lemonyde as an AppImage (${ARCH})"
echo "------------------------------------------------"

command -v cmake >/dev/null 2>&1 || { c_red "cmake not found — install it first (see install.sh --help)."; exit 1; }
command -v pkg-config >/dev/null 2>&1 || { c_red "pkg-config not found — install it first."; exit 1; }
pkg-config --exists Qt6Widgets Qt6Svg Qt6Concurrent 2>/dev/null || command -v qmake6 >/dev/null 2>&1 || {
  c_red "Qt 6 Widgets dev files not found — run ./install.sh's dependency step first."
  exit 1
}
[[ -f "${DESKTOP_SRC}" ]] || { c_red "AppDir/lemonyde.desktop not found."; exit 1; }

# 1. Build the release binary
echo "Building release binary…"
GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
  GENERATOR_ARGS=(-G Ninja)
fi
cmake -S "${ROOT}" -B "${BUILD_DIR}" "${GENERATOR_ARGS[@]}" -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" --parallel

# 2. Fetch packaging tools (once)
mkdir -p "${TOOLS_DIR}"
LINUXDEPLOY="${TOOLS_DIR}/linuxdeploy-${ARCH}.AppImage"
QT_PLUGIN="${TOOLS_DIR}/linuxdeploy-plugin-qt-${ARCH}.AppImage"
APPIMAGETOOL="${TOOLS_DIR}/appimagetool-${ARCH}.AppImage"

fetch() {
  local url="$1" dest="$2"
  if [ ! -f "${dest}" ]; then
    c_yellow "Downloading $(basename "${dest}")…"
    curl -fL -o "${dest}" "${url}"
    chmod +x "${dest}"
  fi
}

fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-${ARCH}.AppImage" "${LINUXDEPLOY}"
fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-${ARCH}.AppImage" "${QT_PLUGIN}"
fetch "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-${ARCH}.AppImage" "${APPIMAGETOOL}"

# 3. Lay out the AppDir (style + SVGs are embedded in the binary).
echo "Assembling AppDir…"
rm -rf "${APPDIR}"
mkdir -p "${APPDIR}/usr/bin" "${APPDIR}/usr/share/applications" "${APPDIR}/usr/share/icons/hicolor/scalable/apps"

cp "${BUILD_DIR}/lemonyde" "${APPDIR}/usr/bin/lemonyde"
cp "${ROOT}/assets/lemonyde.svg" "${APPDIR}/usr/share/icons/hicolor/scalable/apps/lemonyde.svg"
cp "${ROOT}/assets/lemonyde.svg" "${APPDIR}/lemonyde.svg"

cp "${DESKTOP_SRC}" "${APPDIR}/usr/share/applications/lemonyde.desktop"
cp "${DESKTOP_SRC}" "${APPDIR}/lemonyde.desktop"

cat > "${APPDIR}/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export XDG_DATA_DIRS="${HERE}/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec "${HERE}/usr/bin/lemonyde" "$@"
EOF
chmod +x "${APPDIR}/AppRun"

# 4. Bundle shared libraries (Qt 6, its plugins, glib, etc.)
echo "Bundling shared libraries (this is the slow part)…"
export LDAI_OUTPUT="Lemonyde-${ARCH}.AppImage"
if command -v qmake6 >/dev/null 2>&1; then
  export QMAKE="$(command -v qmake6)"
elif command -v qmake >/dev/null 2>&1; then
  export QMAKE="$(command -v qmake)"
fi
export EXTRA_QT_MODULES="svg"
if [[ -n "${QMAKE:-}" ]]; then
  QT_PLUGINS_DIR="$("${QMAKE}" -query QT_INSTALL_PLUGINS 2>/dev/null || true)"
  if [[ -f "${QT_PLUGINS_DIR}/platforms/libqwayland-generic.so" ]]; then
    export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so"
  fi
fi
PATH="${TOOLS_DIR}:${PATH}" "${LINUXDEPLOY}" \
  --appdir "${APPDIR}" \
  --executable "${APPDIR}/usr/bin/lemonyde" \
  --desktop-file "${APPDIR}/usr/share/applications/lemonyde.desktop" \
  --icon-file "${APPDIR}/lemonyde.svg" \
  --plugin qt \
  --output appimage

mv Lemonyde-*.AppImage "${ROOT}/Lemonyde-${ARCH}.AppImage" 2>/dev/null || true

c_green "Done!"
echo
echo "Share this one file with your friends:"
echo "  ${ROOT}/Lemonyde-${ARCH}.AppImage"
echo
echo "They just need to:"
echo "  chmod +x Lemonyde-${ARCH}.AppImage"
echo "  ./Lemonyde-${ARCH}.AppImage"
echo
c_yellow "Note: AppImages built on an older distro tend to run on newer ones fine"
c_yellow "(thanks to glibc backward compatibility), but not always the reverse. If you"
c_yellow "can, build this on something like Ubuntu 22.04/24.04 rather than a rolling release."
