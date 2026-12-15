#!/bin/bash
# tests/t33_lcepf/build_emu.sh <mipsel-linux-gcc> <out.o> [header-dir] [kernel] : the T33 LCE / LSF per-frame path as a mipsel
# relocatable object; "kernel": with the optimisation flags of the kernel build (-Os -ffreestanding ...), for the cost guard
set -e
HERE=$(cd "$(dirname "$0")" && pwd); D=${3:-$HERE/../../driver/t32}; [ -n "$D" ] || D=$HERE/../../driver/t32
OPT="-O1 -fno-builtin"
[ "$4" != kernel ] || OPT="-Os -mno-check-zero-division -fno-delete-null-pointer-checks -fno-strict-overflow -fconserve-stack -ffreestanding"
$1 $OPT -g0 -march=mips32r2 -msoft-float -fno-pic -mno-abicalls -G0 -mno-shared -mlong-calls -fno-strict-aliasing -Wall -Werror \
	-Wno-unused-function -I$D $HERE/lcepf_emu.c -c -o $2
