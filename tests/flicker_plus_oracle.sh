#!/bin/bash
# oimp_flicker_plus (openimp #1161): driver/common/tx_isp_flicker.h against the generated T41 vendor
# tisp_ae_fliker_detect, byte for byte, plus the synthetic scene table.  The generated register-form body is the frozen
# copy tests/flicker_plus/vendor_fliker_ref.inc (the driver carries the function as readable C since openimp #539).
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
grep -q harness_ok $W/top.h && grep -q harness_dispatch $W/top.h && grep -q 'tg < 0x1000U' $W/top.h && grep -q 'section(".vdata")' $W/top.h || { echo "flicker_plus_oracle: FAIL prep (vae.h changed)"; exit 1; }
REF=$HERE/flicker_plus/vendor_fliker_ref.inc
grep -q 'u64 noinline vae_tisp_ae_fliker_detect' $REF || { echo "flicker_plus_oracle: FAIL no vendor translation"; exit 1; }
# the driver must still carry the function (as C, proven against the vendor module by oracle_t41_ae_c.py --flick)
grep -q '^static void t41ae_fliker_detect(' $REPO/driver/t41/tx_isp_t41_ae_c.inc && grep -qx 'tisp_ae_fliker_detect' $REPO/tools/t41_vae/c_functions.txt || { echo "flicker_plus_oracle: FAIL tisp_ae_fliker_detect is neither generated nor in the C file"; exit 1; }
sed -e 's/^static const u8 vae_rodata\(\[[0-9]*\]\) __aligned(8)/static u8 vae_rodata\1 __aligned(8) __attribute__((section(".vdata")))/' \
    $REF > $W/gen.inc
grep -q '^static u8 vae_rodata.*section(".vdata")' $W/gen.inc || { echo "flicker_plus_oracle: FAIL rodata patch did not apply (vendor_fliker_ref.inc changed)"; exit 1; }
gcc -O1 -g0 -falign-functions=16 -no-pie -fno-pie -w -fno-strict-aliasing -Wl,--section-start=.vdata=0x30000000 -I$W \
	-DVAE_TOP="\"$W/top.h\"" -DVAE_INC="\"$W/gen.inc\"" $HERE/flicker_plus/flicker_oracle.c -lm -o $W/o
# the core itself must build warning-free
gcc -O1 -Wall -Wextra -Werror -fsyntax-only -include stdint.h -x c $REPO/driver/common/tx_isp_flicker.h
setarch -R $W/o
