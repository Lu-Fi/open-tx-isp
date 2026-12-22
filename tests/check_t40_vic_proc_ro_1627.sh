#!/bin/sh
# openimp #1627 guard: the debug proc reader regtrace_debug_proc_show_vic_regs maps a channel to its VIC register
# bank with the read-only t40_vic_index_slot (no store to the live selector +0x24c / mux +0x270 words, no stock error
# print) and never calls tx_isp_vic_index_cal (which stores selector[slot] / mux[slot] like stock).  Host run over
# mirror 1/2/3/other x sync x attr x idx 0..2: the helper leaves the VIC object byte-equal and returns the slot / mux
# tx_isp_vic_index_cal stores.  --mutate: source mutants must fail.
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
proc = grab('static void regtrace_debug_proc_show_vic_regs(struct seq_file *m)\n{')
if 'tx_isp_vic_index_cal(' in proc or 't40_vic_index_slot(vic_dev, ch, &mux, 0)' not in proc:
    sys.exit('proc reader does not use the read-only slot helper')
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
static uint8_t vic[0x8a4] __attribute__((aligned(8))), ref[0x8a4];
static uint8_t at[3][64] __attribute__((aligned(8)));
int main(void)
{
    int m, sy, cfg, idx, bad = 0;
    for (m = 0; m < 5; m++) for (sy = 0; sy < 8; sy++) for (cfg = 0; cfg < 64; cfg++) for (idx = 0; idx < 3; idx++) {
        unsigned ch, slot, mux = 0xdead, ex_slot;
        memset(vic, 0x5a, sizeof(vic));
        for (ch = 0; ch < 3; ch++) {
            unsigned c = (cfg >> (2 * ch)) & 3;
            memset(at[ch], 0, sizeof(at[ch]));
            *(uint32_t *)(at[ch] + 20) = c == 3 ? 0 : 1; at[ch][40] = c == 2 ? 0 : 1;
            *(uint32_t *)(vic + 0x148 + ch * 0x60) = c == 0 ? 0 : (uint32_t)(uintptr_t)at[ch];
            *(uint32_t *)(vic + 564 + ch * 4) = (sy >> ch) & 1;
        }
        *(uint32_t *)(vic + 0x314) = m == 4 ? 7 : (unsigned)m;
        memcpy(ref, vic, sizeof(vic));
        nprint = 0;
        slot = t40_vic_index_slot((uintptr_t)vic, (uint32_t)idx, &mux, 0);
        if (memcmp(ref, vic, sizeof(vic)) || nprint) {
            if (bad++ < 5) printf("case %d/%d/%d/%d: helper wrote the VIC object or printed\n", m, sy, cfg, idx);
            continue;
        }
        ex_slot = (unsigned)tx_isp_vic_index_cal((uintptr_t)vic, (uint32_t)idx);
        if (slot != ex_slot || mux != *(uint32_t *)(vic + 0x270 + ex_slot * 4))
            if (bad++ < 5) printf("case %d/%d/%d/%d: slot %u/%u mux %u\n", m, sy, cfg, idx, slot, ex_slot, mux);
    }
    printf("%s\n", bad ? "FAIL" : "ok");
    return bad != 0;
}
EOF
	$CC -O1 -w -fno-pie -no-pie -I"$w" -o "$w/h" "$w/h.c" && "$w/h" | tail -1 | grep -qx ok
}
run "$f" || { echo "FAIL: the VIC proc reader is not read-only"; exit 1; }
if [ $mut = 1 ]; then
	t=$w/m.c; n=0; k=0
	for s in 's/uint32_t idx = t40_vic_index_slot(vic_dev, ch, \&mux, 0);/uint32_t idx = (uint32_t)tx_isp_vic_index_cal(vic_dev, ch);/' \
		's/    \*mux_out = slot < 3 ? mux\[slot\] : 0;/    *mux_out = slot < 3 ? mux[slot] : 0; *(uint32_t *)(vic_addr + REGTRACE_VIC_INDEX_OFFSET + slot * 4) = idx;/' \
		's/if (n_type1 >= 2 \&\& report)/if (n_type1 >= 2)/' \
		's/        if (report)$/        if (1)/'; do
		n=$((n + 1)); sed "$s" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "mutant $n did not apply: $s"; exit 1; fi
		run "$t" 2>/dev/null && { echo "mutant $n survived: $s"; exit 1; }
		k=$((k + 1))
	done
	echo "mutants: $k/$n killed"
fi
echo "check_t40_vic_proc_ro_1627: ok"
