#!/bin/bash
# oimp_flicker_plus (openimp #1161): driver/common/tx_isp_flicker.h against the generated T41 vendor
# tisp_ae_fliker_detect (driver/t41/tx_isp_t41_vae_gen.inc), byte for byte, plus the synthetic scene table.
# Same preparation of the generated code as t41_vae_diff.sh (host build, data below 4 GB, MAP_32BIT stack).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); REPO=$HERE/..
W=$(mktemp -d); [ -n "$KEEP" ] || trap 'rm -rf $W' EXIT
sed -n '/^#include "tx_isp_t41_vae_gen.inc"/q;p' $REPO/driver/t41/tx_isp_t41_vae.h > $W/top.h
sed -i -e 's/^\(static u32 vae_[a-z_]*\[[^;]*\)\(;\)/\1 __attribute__((section(".vdata")))\2/' \
       -e 's/a >= 0x80000000U \&\& a < 0xfffff000U \&\& !(a \& align)/harness_ok(a, align)/' \
       -e 's/tg < 0x80000000U || (tg \& 3)/tg < 0x1000U || (tg \& 3)/' \
       -e 's/return ((vae_fn_t)(uintptr_t)tg)(a0, a1, a2, a3, sp);/return harness_dispatch(tg, a0, a1, a2, a3, sp);/' $W/top.h
echo '#endif' >> $W/top.h
grep -q harness_ok $W/top.h && grep -q harness_dispatch $W/top.h || { echo "flicker_plus_oracle: FAIL prep (vae.h changed)"; exit 1; }
grep -q 'u64 noinline vae_tisp_ae_fliker_detect' $REPO/driver/t41/tx_isp_t41_vae_gen.inc || { echo "flicker_plus_oracle: FAIL no vendor translation"; exit 1; }
sed -e 's/^static const u8 vae_rodata\(\[[0-9]*\]\) __aligned(8)/static u8 vae_rodata\1 __aligned(8) __attribute__((section(".vdata")))/' \
    $REPO/driver/t41/tx_isp_t41_vae_gen.inc > $W/gen.inc
gcc -O1 -g0 -falign-functions=16 -no-pie -fno-pie -w -fno-strict-aliasing -Wl,--section-start=.vdata=0x30000000 -I$W \
	-DVAE_TOP="\"$W/top.h\"" -DVAE_INC="\"$W/gen.inc\"" $HERE/flicker_plus/flicker_oracle.c -lm -o $W/o
# the core itself must build warning-free
gcc -O1 -Wall -Wextra -Werror -fsyntax-only -include stdint.h -x c $REPO/driver/common/tx_isp_flicker.h
setarch -R $W/o
