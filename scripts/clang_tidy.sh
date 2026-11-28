#!/usr/bin/env bash
# Статический анализ всех единиц трансляции по базе команд CMake.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="$root/build/debug/tidy"
tidy="${CLANG_TIDY:-clang-tidy-18}"
if ! "$tidy" --version | grep -Eq 'version 18\.'; then
    echo "Требуется clang-tidy версии 18 (или переменная CLANG_TIDY)." >&2
    exit 1
fi
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER="${CXX:-clang++-18}" -DTHREAD_POOL_WERROR=ON
mapfile -d '' sources < <(find "$root/src" "$root/tests" "$root/examples" \
    -type f -name '*.cpp' -print0)
"$tidy" -p "$build" "${sources[@]}"
