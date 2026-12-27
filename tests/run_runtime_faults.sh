#!/bin/sh
# Builds and runs the LVM2 runtime tests with ASan/UBSan (POSIX host, SDL2 dev).
set -eu
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
san="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all"
# shellcheck disable=SC2046,SC2086
${CC:-cc} -std=gnu11 -Wall -Wextra $san -Werror=implicit-function-declaration \
    -Werror=incompatible-pointer-types $(sdl2-config --cflags) \
    -Itests/stubs -Iengine/source tests/test_runtime_faults.c \
    engine/source/abilities.c engine/source/lvm2_format.c \
    engine/source/physics.c engine/source/vb.c \
    engine/source/presentation.c engine/source/opening_scene.c \
    engine/source/opening_motion.c \
    $(sdl2-config --libs) -lm -o "$out/runtime-faults"
"$out/runtime-faults"
