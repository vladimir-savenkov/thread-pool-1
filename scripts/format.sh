#!/usr/bin/env bash
# Проверка стиля; --fix форматирует исходники на месте.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
formatter="${CLANG_FORMAT:-clang-format-18}"
if ! "$formatter" --version | grep -Eq 'version 18\.'; then
    echo "Требуется clang-format версии 18 (или переменная CLANG_FORMAT)." >&2
    exit 1
fi
case "${1:-}" in
    "") options=(--dry-run --Werror) ;;
    --fix) options=(-i) ;;
    *) echo "Использование: bash scripts/format.sh [--fix]" >&2; exit 1 ;;
esac
mapfile -d '' sources < <(find "$root/include" "$root/src" "$root/tests" "$root/examples" \
    -type f \( -name '*.cpp' -o -name '*.h' \) -print0)
"$formatter" "${options[@]}" "${sources[@]}"
