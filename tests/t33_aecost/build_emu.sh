#!/bin/bash
# tests/t33_aecost/build_emu.sh <mipsel-linux-gcc> <out.o> [header-dir] [extra cflags] : the T33 per-frame AE as a mipsel
# relocatable object with the optimisation flags of the kernel build (-Os -ffreestanding ...)
set -e
HERE=$(cd "$(dirname "$0")" && pwd); D=${3:-$HERE/../../driver/t32}; [ -n "$D" ] || D=$HERE/../../driver/t32
$1 -Os -mno-check-zero-division -fno-delete-null-pointer-checks -fno-strict-overflow -fconserve-stack -ffreestanding -g0 -march=mips32r2 -msoft-float -fno-pic -mno-abicalls -G0 -mno-shared -mlong-calls -fno-strict-aliasing -Wall -Werror \
	-Wno-unused-function $4 -I$D $HERE/aecost_emu.c -c -o $2
