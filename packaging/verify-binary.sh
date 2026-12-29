#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-}"
if [ -z "${BIN}" ] || [ ! -f "${BIN}" ]; then
  echo "Usage: $0 <path-to-kdropshelf-binary>" >&2
  exit 1
fi

FILE_INFO="$(file "${BIN}")"
if ! grep -q "stripped" <<< "${FILE_INFO}"; then
  echo "Binary is not stripped: ${FILE_INFO}" >&2
  exit 1
fi
if grep -q "not stripped" <<< "${FILE_INFO}"; then
  echo "Binary reports 'not stripped': ${FILE_INFO}" >&2
  exit 1
fi

SECTIONS="$(readelf -S "${BIN}")"
if grep -Eq '\.(debug_|symtab)' <<< "${SECTIONS}"; then
  echo "Binary contains debug or symtab sections: ${BIN}" >&2
  exit 1
fi

if strings "${BIN}" > /tmp/kdropshelf_strings.$$ && grep -q 'smoke-test' /tmp/kdropshelf_strings.$$; then
  rm -f /tmp/kdropshelf_strings.$$
  echo "Binary contains forbidden 'smoke-test' string: ${BIN}" >&2
  exit 1
fi
rm -f /tmp/kdropshelf_strings.$$

echo "Verified clean stripped release binary: ${BIN}"
