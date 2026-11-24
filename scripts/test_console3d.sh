#!/usr/bin/env bash
set -euo pipefail
cd /work
clang -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Wno-unused-function -Isrc tests/test_console3d.c -fuse-ld=lld -lm -o build/test-console3d
build/test-console3d
