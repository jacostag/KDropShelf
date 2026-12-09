#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
PREFIX="${HOME}/.local"

echo "==> Configuring KDropShelf (prefix: ${PREFIX})..."
cmake -B "${BUILD_DIR}" -S "${ROOT_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="${PREFIX}" \
  -DKDE_INSTALL_SYSTEMDUSERUNITDIR="${HOME}/.config/systemd/user" \
  -DBUILD_TESTING=OFF

echo "==> Building..."
cmake --build "${BUILD_DIR}"

echo "==> Installing to ${PREFIX}..."
cmake --install "${BUILD_DIR}"

echo "==> Registering KWin 6 cursor-shake script..."
if kpackagetool6 -t KWin/Script -s kdropshelf-shake >/dev/null 2>&1; then
  kpackagetool6 -t KWin/Script -u "${ROOT_DIR}/kwin/kdropshelf-shake"
else
  kpackagetool6 -t KWin/Script -i "${ROOT_DIR}/kwin/kdropshelf-shake"
fi

kwriteconfig6 --file kwinrc --group Plugins --key kdropshelf-shakeEnabled true

QDBUS_BIN="$(command -v qdbus6 || command -v qdbus-qt6 || true)"
if [[ -n "${QDBUS_BIN}" ]]; then
  "${QDBUS_BIN}" org.kde.KWin /KWin reconfigure || true
fi

echo "==> Enabling and starting systemd --user service..."
systemctl --user daemon-reload
systemctl --user enable --now kdropshelf.service

echo "==> Done! Press Meta+Shift+D, drag to the right screen edge, or shake your cursor."
