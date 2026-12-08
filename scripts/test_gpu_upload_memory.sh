#!/usr/bin/env bash
set -euo pipefail
cd /work
mkdir -p build/gpu-upload-memory
clang -std=c11 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Isrc -Ivendor/parallel-n64/mupen64plus-video-paraLLEl/parallel-rdp/vulkan-headers/include tests/test_gpu_upload_memory.c -o build/gpu-upload-memory/test
build/gpu-upload-memory/test
