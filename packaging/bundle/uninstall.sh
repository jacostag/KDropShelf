#!/usr/bin/env bash
set -euo pipefail

PREFIX="${PREFIX:-/usr/local}"

rm -f "${PREFIX}/bin/kdropshelf" \
  "${PREFIX}/lib/systemd/user/kdropshelf.service" \
  "${PREFIX}/share/applications/org.kde.kdropshelf.desktop" \
  "${PREFIX}/share/metainfo/org.kde.kdropshelf.metainfo.xml" \
  "${PREFIX}/share/kio/servicemenus/kdropshelf-servicemenu.desktop"

rm -rf "${PREFIX}/share/kwin/scripts/kdropshelf-shake" \
  "${PREFIX}/share/plasma/plasmoids/org.kde.kdropshelf.applet"

rm -f "${PREFIX}/share/icons/breeze/status/22/kdropshelf-tray-"*.svg \
  "${PREFIX}/share/icons/breeze-dark/status/22/kdropshelf-tray-"*.svg \
  "${PREFIX}/share/icons/hicolor/scalable/status/kdropshelf-tray-"*.svg \
  "${PREFIX}/share/icons/hicolor/scalable/apps/kdropshelf.svg"

echo "Uninstalled KDropShelf from ${PREFIX}"
