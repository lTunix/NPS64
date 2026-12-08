#!/usr/bin/env bash
set -euo pipefail
cd /work
clang -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Itests/mocks/thread_roles -Isrc tests/test_ps4_thread_roles.c src/ps4_thread_roles.c -fuse-ld=lld -o build/test-ps4-thread-roles
build/test-ps4-thread-roles
