#!/usr/bin/env bash
# Отдельная сборка и все CTest-проверки под выбранным санитайзером.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
sanitizer="${1:-}"
case "$sanitizer" in
    address) name=asan ;;
    thread) name=tsan ;;
    memory) name=msan ;;
    *) echo "Использование: bash scripts/sanitizers.sh address|thread|memory [libcxx-prefix]" >&2
       exit 1 ;;
esac
options=()
if [[ "$sanitizer" == memory ]]; then
    prefix="${2:-$root/build/debug/msan-libcxx}"
    options+=("-DTHREAD_POOL_MSAN_LIBCXX=$prefix")
fi
build="$root/build/debug/$name"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER="${CXX:-clang++-18}" -DTHREAD_POOL_WERROR=ON \
    "-DTHREAD_POOL_SANITIZER=$sanitizer" "${options[@]}"
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:halt_on_error=1}"
export TSAN_OPTIONS="${TSAN_OPTIONS:-halt_on_error=1:exitcode=66}"
export MSAN_OPTIONS="${MSAN_OPTIONS:-halt_on_error=1:exit_code=86}"
ctest --test-dir "$build" --output-on-failure
