#!/usr/bin/env bash
set -euo pipefail

REQUIRE_CHANGELOG=0
if [ "${1:-}" = "--require-changelog" ]; then
  REQUIRE_CHANGELOG=1
elif [ -n "${1:-}" ]; then
  echo "Usage: $0 [--require-changelog]" >&2
  exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

VERSION="$(sed -n 's/^project(KDropShelf VERSION \([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -n1)"
if [ -z "${VERSION}" ]; then
  echo "ERROR: Failed to extract version from CMakeLists.txt" >&2
  exit 1
fi

fail=0
check_val() {
  local label="$1"
  local actual="$2"
  if [ "${actual}" != "${VERSION}" ]; then
    echo "ERROR: Version mismatch in ${label}: expected '${VERSION}', found '${actual:-<empty>}'" >&2
    fail=1
  fi
}

FLAKE_VER="$(sed -n 's/^[[:space:]]*version = "\([^"]*\)";/\1/p' flake.nix | head -n1)"
check_val "flake.nix" "${FLAKE_VER}"

PKGBUILD_VER="$(sed -n 's/^pkgver=\([^[:space:]]*\)/\1/p' packaging/PKGBUILD | head -n1)"
check_val "packaging/PKGBUILD" "${PKGBUILD_VER}"

PLASMOID_VER="$(python3 -c 'import json; print(json.load(open("plasmoid/org.kde.kdropshelf.applet/metadata.json"))["KPlugin"]["Version"])')"
check_val "plasmoid/org.kde.kdropshelf.applet/metadata.json" "${PLASMOID_VER}"

KWIN_VER="$(python3 -c 'import json; print(json.load(open("kwin/kdropshelf-shake/metadata.json"))["KPlugin"]["Version"])')"
check_val "kwin/kdropshelf-shake/metadata.json" "${KWIN_VER}"

FLATPAK_FILE="packaging/experimental/flatpak/org.kde.kdropshelf.yml"
if [ ! -f "${FLATPAK_FILE}" ] && [ -f "packaging/flatpak/org.kde.kdropshelf.yml" ]; then
  FLATPAK_FILE="packaging/flatpak/org.kde.kdropshelf.yml"
fi
FLATPAK_VER="$(sed -n 's/^[[:space:]]*tag:[[:space:]]*v\([0-9][0-9.]*\)/\1/p' "${FLATPAK_FILE}" | head -n1)"
check_val "${FLATPAK_FILE}" "${FLATPAK_VER}"

METAINFO_VER="$(sed -n 's/.*<release version="\([^"]*\)".*/\1/p' packaging/org.kde.kdropshelf.metainfo.xml | head -n1)"
check_val "packaging/org.kde.kdropshelf.metainfo.xml" "${METAINFO_VER}"

if [ "${REQUIRE_CHANGELOG}" -eq 1 ]; then
  CHANGELOG_SECTION="$(awk -v ver="v${VERSION}" '
    $0 ~ "^## \\[" ver "\\]" { found=1; next }
    found && /^## \[/ { exit }
    found && NF { print }
  ' CHANGELOG.md)"
  if [ -z "${CHANGELOG_SECTION}" ]; then
    echo "ERROR: CHANGELOG.md is missing a non-empty '## [v${VERSION}]' section" >&2
    fail=1
  fi
fi

if [ "${fail}" -ne 0 ]; then
  exit 1
fi

echo "OK: All version manifests match ${VERSION}"
