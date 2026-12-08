#!/usr/bin/env bash
set -euo pipefail
cd /work
mkdir -p build/rdp-group-mask
clang -std=c11 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Isrc tests/test_rdp_group_mask.c -o build/rdp-group-mask/test
build/rdp-group-mask/test
