#!/usr/bin/env bash
set -euo pipefail
cd /work
mkdir -p build
clang -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Isrc tests/test_ui_audio.c -o build/test-ui-audio
build/test-ui-audio
