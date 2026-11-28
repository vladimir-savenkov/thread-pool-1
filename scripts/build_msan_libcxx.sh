#!/usr/bin/env bash
# MSan требует инструментировать также стандартную библиотеку C++.
# Версия LLVM закреплена, чтобы локальная сборка совпадала с кешем CI.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
prefix="${1:-$root/build/debug/msan-libcxx}"
source_dir="$root/build/debug/llvm-project-18.1.8"
build="$root/build/debug/msan-libcxx-build"
mkdir -p "$root/build/debug"
if [[ ! -d "$source_dir/.git" ]]; then
    git clone --depth 1 --filter=blob:none --sparse --branch llvmorg-18.1.8 \
        https://github.com/llvm/llvm-project.git "$source_dir"
fi
git -C "$source_dir" sparse-checkout set \
    runtimes libcxx libcxxabi libunwind cmake llvm/cmake llvm/utils/llvm-lit
cmake -S "$source_dir/runtimes" -B "$build" -G Ninja \
    -C "$source_dir/libcxx/cmake/caches/Generic-msan.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 \
    '-DLLVM_ENABLE_RUNTIMES=libcxx;libcxxabi' \
    "-DCMAKE_INSTALL_PREFIX=$prefix" \
    -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXXABI_INCLUDE_TESTS=OFF \
    -DLIBCXX_INCLUDE_BENCHMARKS=OFF
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
cmake --install "$build"
