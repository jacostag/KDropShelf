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

echo "==> Configuring XDG Autostart (no systemd required)..."
systemctl --user disable --now kdropshelf.service 2>/dev/null || true
pkill -x kdropshelf 2>/dev/null || true

AUTOSTART_DIR="${XDG_CONFIG_HOME:-${HOME}/.config}/autostart"
mkdir -p "${AUTOSTART_DIR}"
cat > "${AUTOSTART_DIR}/org.kde.kdropshelf.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=KDropShelf
GenericName=Floating Drag-and-Drop Shelf
Comment=Dropover-style floating staging shelf for KDE Plasma 6 Wayland
Exec=${PREFIX}/bin/kdropshelf
Icon=kdropshelf
StartupNotify=false
Terminal=false
X-KDE-autostart-phase=2
EOF

echo "==> Starting KDropShelf..."
nohup "${PREFIX}/bin/kdropshelf" >/dev/null 2>&1 &
disown || true

echo "==> Done! Press Meta+Shift+D, drag to the right screen edge, or shake your cursor."
