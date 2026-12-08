#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
core_dir="${1:?Pass a prepared Next build copy (not the source checkout)}"
python3 scripts/patch_next_rsp_jit.py "$core_dir"
mkdir -p build/next-rsp-jit
"${CXX:-g++}" -std=c++17 -DNPS64_RSP_JIT_TEST -O1 -g \
  -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror \
  -include cstddef -I"$core_dir/mupen64plus-rsp-paraLLEl" \
  tests/test_next_rsp_jit.cpp "$core_dir/mupen64plus-rsp-paraLLEl/jit_allocator.cpp" \
  -Wl,--wrap=mprotect -o build/next-rsp-jit/test
build/next-rsp-jit/test
