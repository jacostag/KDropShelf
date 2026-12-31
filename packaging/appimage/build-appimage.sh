#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-}"
BUILD_DIR="${2:-build}"
OUT_DIR="${3:-out}"

if [ -z "${VERSION}" ]; then
  echo "Usage: $0 <version> [build-dir] [out-dir]" >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
APPDIR="${PWD}/AppDir"
TOOLS_DIR="${APPIMAGE_TOOLS_DIR:-${PWD}/appimage-tools}"

rm -rf "${APPDIR}"
mkdir -p "${APPDIR}" "${OUT_DIR}" "${TOOLS_DIR}"

DESTDIR="${APPDIR}" cmake --install "${BUILD_DIR}" --strip
"${REPO_ROOT}/packaging/verify-binary.sh" "${APPDIR}/usr/bin/kdropshelf"

# Ensure linuxdeploy and its Qt plugin are available (supports CI extract-and-run without FUSE).
if [ ! -x "${TOOLS_DIR}/linuxdeploy-x86_64.AppImage" ]; then
  curl -fsSL -o "${TOOLS_DIR}/linuxdeploy-x86_64.AppImage" \
    "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
  chmod +x "${TOOLS_DIR}/linuxdeploy-x86_64.AppImage"
fi
if [ ! -x "${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage" ]; then
  curl -fsSL -o "${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage" \
    "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
  chmod +x "${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"
fi

export APPIMAGE_EXTRACT_AND_RUN=1
export NO_STRIP=1
export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake || true)}"
export QML_SOURCES_PATHS="${REPO_ROOT}/src/qml"
export VERSION="${VERSION}"

"${TOOLS_DIR}/linuxdeploy-x86_64.AppImage" \
  --appdir "${APPDIR}" \
  --desktop-file "${APPDIR}/usr/share/applications/org.kde.kdropshelf.desktop" \
  --icon-file "${APPDIR}/usr/share/icons/hicolor/scalable/apps/kdropshelf.svg" \
  --plugin qt \
  --output appimage

OUT_FILE="${OUT_DIR}/kdropshelf-${VERSION}-x86_64.AppImage"
GENERATED="$(find . -maxdepth 1 -name '*.AppImage' -print -quit)"
if [ -z "${GENERATED}" ]; then
  echo "Failed to locate generated AppImage" >&2
  exit 1
fi
mv -f "${GENERATED}" "${OUT_FILE}"
chmod +x "${OUT_FILE}"
echo "Built AppImage: ${OUT_FILE}"
