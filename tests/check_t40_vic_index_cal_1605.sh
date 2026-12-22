#!/bin/sh
# openimp #1605 guard: tx_isp_vic_index_cal computes slot / selector / mux like stock tx-isp-t40.ko (md5 b311092b,
# 0xb68..0xd80; the merge oracle runs it against the vendor ko).  The function text is compiled on the host and run
# over mirror 1/2/3/other x sync flags x attr (+20, byte +40, NULL) x idx 0..2; the expected values are the stock
# branch table (reference below, from the disassembly).  --mutate: source mutants must fail.
set -e
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-driver/t40}; f=$d/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]"; exit 2; }
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT

run() {
	python3 - "$1" "$w/fn.c" <<'EOF' || return 1
import re, sys
src = open(sys.argv[1]).read()
def grab(sig):
    i = src.index(sig); j = src.index('\n}\n', i); return src[i:j + 3]
out = grab('static int t40_vic_attr_is(') + grab('static uint32_t t40_vic_index_slot(uintptr_t vic_addr, uint32_t idx, uint32_t *mux_out, int report)\n{') + grab('int64_t tx_isp_vic_index_cal(uintptr_t vic_addr, uint32_t index_arg)\n{')
open(sys.argv[2], 'w').write(out)
EOF
	cat > "$w/h.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define REGTRACE_VIC_INDEX_OFFSET 0x24cU
#define REGTRACE_VIC_CTRL_WORD_OFFSET 0x270U
#define REGTRACE_VIC_DUAL_CTRL_MIRROR_OFFSET 0x314U
static int nprint;
static void isp_printf(int l, const char *f, ...) { (void)l; (void)f; nprint++; }
#include "fn.c"
static uint8_t vic[0x8a4] __attribute__((aligned(8)));
static uint8_t at[3][64] __attribute__((aligned(8)));
int main(void)
{
    int m, sy, cfg, idx, bad = 0;
    for (m = 0; m < 5; m++) for (sy = 0; sy < 8; sy++) for (cfg = 0; cfg < 64; cfg++) for (idx = 0; idx < 3; idx++) {
        unsigned mirror = m == 4 ? 7 : (unsigned)m, ch, s0 = 0, slot, mux, ex_slot, ex_mux, ok[3], a20[3], a40[3];
        int isnull[3];
        memset(vic, 0x5a, sizeof(vic));
        for (ch = 0; ch < 3; ch++) {
            unsigned c = (cfg >> (2 * ch)) & 3;          /* 0 NULL, 1 +20=1/+40=1, 2 +20=1/+40=0, 3 +20=0/+40=1 */
            isnull[ch] = c == 0; a20[ch] = c == 3 ? 0 : 1; a40[ch] = c == 2 ? 0 : 1;
            memset(at[ch], 0, sizeof(at[ch]));
            *(uint32_t *)(at[ch] + 20) = a20[ch]; at[ch][40] = (uint8_t)a40[ch];
            *(uint32_t *)(vic + 0x148 + ch * 0x60) = isnull[ch] ? 0 : (uint32_t)(uintptr_t)at[ch];
            *(uint32_t *)(vic + 564 + ch * 4) = (sy >> ch) & 1;
            ok[ch] = !isnull[ch] && a20[ch] == 1 && a40[ch] == 1;
            if (((sy >> ch) & 1) && ok[ch]) s0++;
        }
        *(uint32_t *)(vic + 0x314) = mirror;
        /* stock branch table (0xc24..0xd7c) */
        if (mirror == 1) { ex_slot = s0 != 0; ex_mux = (unsigned)idx == ex_slot ? 0 : 2; }
        else if (mirror == 2) {
            ex_slot = s0 == 0 ? !( !isnull[idx] && a20[idx] == 1) : ok[idx];
            ex_mux = (unsigned)idx == ex_slot ? 0 : 2;
        } else if (mirror == 3) {
            if (!isnull[idx] && a20[idx] == 1 && a40[idx] == 0) { ex_slot = 0; ex_mux = idx == 0 ? 0 : 2; }
            else { ex_slot = (unsigned)idx; ex_mux = 0; }
        } else { ex_slot = 0; ex_mux = 0; }
        nprint = 0;
        slot = (unsigned)tx_isp_vic_index_cal((uintptr_t)vic, (uint32_t)idx);
        mux = *(uint32_t *)(vic + 0x270 + ex_slot * 4);
        if (slot != ex_slot || *(uint32_t *)(vic + 0x24c + ex_slot * 4) != (unsigned)idx || mux != ex_mux ||
            nprint != (s0 >= 2) + (mirror < 1 || mirror > 3)) {
            if (bad++ < 5)
                printf("case mirror %u sync %d cfg %d idx %d: slot %u/%u mux %u/%u prints %d\n",
                       mirror, sy, cfg, idx, slot, ex_slot, mux, ex_mux, nprint);
        }
    }
    printf("%s\n", bad ? "FAIL" : "ok");
    return bad != 0;
}
EOF
	$CC -O1 -w -fno-pie -no-pie -I"$w" -o "$w/h" "$w/h.c" && "$w/h" | tail -1 | grep -qx ok
}

run "$f" || { echo "FAIL: tx_isp_vic_index_cal does not follow the stock branch table"; exit 1; }
if [ $mut = 1 ]; then
	t=$w/m.c; n=0; k=0
	for s in 's/slot = n_type1 != 0;/slot = idx;/' \
		's/mux\[slot\] = idx == slot ? 0 : 2;/mux[slot] = idx == slot ? 0 : 1;/' \
		's/slot = !(attr \&\& \*(uint32_t \*)(attr + 20) == 1);/slot = attr \&\& *(uint32_t *)(attr + 20) == 1;/' \
		's/if (t40_vic_attr_is(vic_addr, idx, 0)) {/if (t40_vic_attr_is(vic_addr, idx, 1)) {/' \
		's/if (n_type1 >= 2 \&\& report)/if (n_type1 >= 1 \&\& report)/' \
		's/== 1 \&\& t40_vic_attr_is(vic_addr, ch, 1))/== 1)/' \
		's/= slot < 3 ? mux\[slot\] : 0;/= idx;/'; do
		n=$((n + 1)); sed "$s" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "mutant $n did not apply: $s"; exit 1; fi
		run "$t" && { echo "mutant $n survived: $s"; exit 1; }
		k=$((k + 1))
	done
	echo "mutants: $k/$n killed"
fi
echo "check_t40_vic_index_cal_1605: ok"
