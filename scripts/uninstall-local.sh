#!/usr/bin/env bash
set -euo pipefail

echo "==> Stopping KDropShelf and disabling autostart..."
systemctl --user disable --now kdropshelf.service 2>/dev/null || true
pkill -x kdropshelf 2>/dev/null || true
rm -f "${XDG_CONFIG_HOME:-${HOME}/.config}/autostart/org.kde.kdropshelf.desktop"

echo "==> Removing KWin 6 cursor-shake script..."
kwriteconfig6 --file kwinrc --group Plugins --key kdropshelf-shakeEnabled false 2>/dev/null || true
kpackagetool6 -t KWin/Script -r kdropshelf-shake 2>/dev/null || true

QDBUS_BIN="$(command -v qdbus6 || command -v qdbus-qt6 || true)"
if [[ -n "${QDBUS_BIN}" ]]; then
  "${QDBUS_BIN}" org.kde.KWin /KWin reconfigure || true
fi

echo "==> Removing installed user-local files..."
rm -f "${HOME}/.local/bin/kdropshelf"
rm -f "${HOME}/.config/systemd/user/kdropshelf.service"
rm -f "${HOME}/.local/share/applications/org.kde.kdropshelf.desktop"
rm -f "${HOME}/.local/share/metainfo/org.kde.kdropshelf.metainfo.xml"
rm -f "${HOME}/.local/share/kio/servicemenus/kdropshelf-servicemenu.desktop"
rm -rf "${HOME}/.local/share/kwin/scripts/kdropshelf-shake"
rm -rf "${HOME}/.local/share/plasma/plasmoids/org.kde.kdropshelf.applet"
rm -f "${HOME}/.local/share/icons/breeze/status/22/kdropshelf-tray-"*.svg
rm -f "${HOME}/.local/share/icons/breeze-dark/status/22/kdropshelf-tray-"*.svg
rm -f "${HOME}/.local/share/icons/hicolor/scalable/status/kdropshelf-tray-"*.svg
rm -f "${HOME}/.local/share/icons/hicolor/scalable/apps/kdropshelf.svg"

systemctl --user daemon-reload 2>/dev/null || true
echo "==> KDropShelf uninstalled."
