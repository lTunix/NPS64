#!/usr/bin/env bash
set -euo pipefail
cd /work
clang -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -DNPS64_ASSET_ROOT='"/work/build/stage"' -Isrc tests/test_library_launch.c src/library_ui.c src/cover_match.c src/i18n.c -fuse-ld=lld -lm -o build/test-library-launch
build/test-library-launch
