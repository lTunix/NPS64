#!/usr/bin/env bash
set -euo pipefail
cd /work
mkdir -p build
python3 scripts/ui_font.py build/stage/ui-font.bin
python3 scripts/compile_ui_audio.py build/stage/insert-cartridge.pcm
clang -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -D__ORBIS__ -DNPS64_GPU -DNPS64_TEST_TSC -DUI_AUDIO_PATH='"build/stage/insert-cartridge.pcm"' -DNPS64_UNICODE_FONT_TEST -DUI_FONT_PATH='"build/stage/ui-font.bin"' -DFONT_PATH='"assets/font.bin"' -g -fsanitize=address,undefined -Wall -Wextra -Werror -Wno-unused-parameter -Isrc -idirafter toolchain/OpenOrbis/PS4Toolchain/include tests/test_ps4_backend.c src/platform_ps4.c src/log.c -lm -lpthread -o build/test-ps4-backend-gpu
build/test-ps4-backend-gpu
TEST_TSC=1 build/test-ps4-backend-gpu
TEST_RESERVE_DENIED=1 build/test-ps4-backend-gpu
TEST_MODULE_DENIED=1 build/test-ps4-backend-gpu
TEST_MODULES_PRELOADED=1 build/test-ps4-backend-gpu

TEST_AUDIO=1 build/test-ps4-backend-gpu
TEST_AUDIO=1 TEST_UI_SOUND=1 build/test-ps4-backend-gpu
