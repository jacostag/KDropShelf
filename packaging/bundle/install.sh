#!/usr/bin/env bash
set -euo pipefail

PREFIX="${PREFIX:-/usr/local}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

mkdir -p "${PREFIX}/bin" "${PREFIX}/lib/systemd/user" \
  "${PREFIX}/share/applications" "${PREFIX}/share/metainfo" \
  "${PREFIX}/share/kio/servicemenus" \
  "${PREFIX}/share/kwin/scripts" "${PREFIX}/share/plasma/plasmoids"

install -m 755 "${SCRIPT_DIR}/usr/bin/kdropshelf" "${PREFIX}/bin/kdropshelf"
sed "s|/usr/bin/kdropshelf|${PREFIX}/bin/kdropshelf|g" \
  "${SCRIPT_DIR}/usr/lib/systemd/user/kdropshelf.service" \
  > "${PREFIX}/lib/systemd/user/kdropshelf.service"
install -m 644 "${SCRIPT_DIR}/usr/share/applications/org.kde.kdropshelf.desktop" \
  "${PREFIX}/share/applications/org.kde.kdropshelf.desktop"
install -m 644 "${SCRIPT_DIR}/usr/share/metainfo/org.kde.kdropshelf.metainfo.xml" \
  "${PREFIX}/share/metainfo/org.kde.kdropshelf.metainfo.xml"
install -m 644 "${SCRIPT_DIR}/usr/share/kio/servicemenus/kdropshelf-servicemenu.desktop" \
  "${PREFIX}/share/kio/servicemenus/kdropshelf-servicemenu.desktop"

rm -rf "${PREFIX}/share/kwin/scripts/kdropshelf-shake"
cp -a "${SCRIPT_DIR}/usr/share/kwin/scripts/kdropshelf-shake" \
  "${PREFIX}/share/kwin/scripts/kdropshelf-shake"

rm -rf "${PREFIX}/share/plasma/plasmoids/org.kde.kdropshelf.applet"
cp -a "${SCRIPT_DIR}/usr/share/plasma/plasmoids/org.kde.kdropshelf.applet" \
  "${PREFIX}/share/plasma/plasmoids/org.kde.kdropshelf.applet"

mkdir -p "${PREFIX}/share/icons"
cp -a "${SCRIPT_DIR}/usr/share/icons/." "${PREFIX}/share/icons/"

echo "Installed KDropShelf to ${PREFIX}"
