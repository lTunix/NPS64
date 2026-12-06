#!/usr/bin/env bash
set -euo pipefail
cd /work
mkdir -p build/ui-vulkan
python3 scripts/ui_font.py build/stage/ui-font.bin
flags=(-std=c11 -D_POSIX_C_SOURCE=200809L -DNPS64_ASSET_ROOT='"/work/build/stage"' -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Isrc -Ivendor/parallel-n64/mupen64plus-video-paraLLEl/parallel-rdp/vulkan-headers/include)
sources=(tests/test_ui_vulkan.c src/library_ui.c src/cover_match.c src/i18n.c src/log.c)
clang "${flags[@]}" "${sources[@]}" -lm -lpthread -fuse-ld=lld -o build/ui-vulkan/test-cpu
clang "${flags[@]}" -DNPS64_VULKAN_UI "${sources[@]}" src/ui_gpu.c -lm -lpthread -ldl -fuse-ld=lld -o build/ui-vulkan/test-gpu
ASAN_OPTIONS=detect_leaks=0 build/ui-vulkan/test-cpu > build/ui-vulkan/cpu.log
ASAN_OPTIONS=detect_leaks=0 UI_COPY_PATH=1 build/ui-vulkan/test-gpu > build/ui-vulkan/gpu-copy.log
ASAN_OPTIONS=detect_leaks=0 build/ui-vulkan/test-gpu > build/ui-vulkan/gpu.log
python3 tests/compare_ui_vulkan.py
ASAN_OPTIONS=detect_leaks=0 UI_EXPECT_FALLBACK=1 VK_DRIVER_FILES=/nonexistent/nps64-icd.json build/ui-vulkan/test-gpu > build/ui-vulkan/fallback.log 2>&1
