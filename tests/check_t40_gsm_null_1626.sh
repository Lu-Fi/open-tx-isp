#!/bin/sh
# openimp #1626 guard: tisp_gsm_dual_get_hist with a NULL bin pointer (pstSecGsmOri never set, tisp_sec_init refused)
# acks the bank (write ack,1) and returns without any store / ram write; a valid pointer keeps the vendor flow
# (256 words, 2 * bank).  Host run with a register model.  --mutate: source mutants must fail.
set -e
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-driver/t40}; f=$d/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]"; exit 2; }
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
run() {
	python3 - "$1" "$w/fn.c" <<'PY' || return 1
import sys
src = open(sys.argv[1]).read()
i = src.index('int32_t tisp_gsm_dual_get_hist(uintptr_t *ori, uint32_t sec)\n{'); j = src.index('\n}\n', i)
open(sys.argv[2], 'w').write(src[i:j + 3])
PY
	cat > "$w/h.c" <<'EOF2'
#include <stdint.h>
#include <stdio.h>
static int nw, ack_w[2]; static uint32_t ramw;
static int32_t system_reg_read(uint32_t r) { if (r == 0x1b004 || r == 0x1b044) return 1; return 5; }
static int32_t system_reg_write(uint32_t r, uint32_t v) { nw++; if (r == 0x1b000 || r == 0x1b040) { if (v == 1) ack_w[r == 0x1b040]++; } else ramw++; return 0; }
#include "fn.c"
int main(void) {
    static uint32_t buf[256]; uintptr_t p = 0, q = (uintptr_t)buf; int bad = 0, s;
    for (s = 0; s < 2; s++) {
        nw = ack_w[0] = ack_w[1] = 0; ramw = 0;
        tisp_gsm_dual_get_hist(&p, s);
        if (nw != 1 || ack_w[s] != 1 || ramw) { printf("NULL sec=%d: nw %d ack %d ram %u\n", s, nw, ack_w[s], ramw); bad = 1; }
        nw = ack_w[0] = ack_w[1] = 0; ramw = 0;
        tisp_gsm_dual_get_hist(&q, s);
        if (ack_w[s] != 1 || ramw != 2 || buf[0] != 10 || buf[255] != 10) { printf("valid sec=%d: ack %d ram %u buf %u\n", s, ack_w[s], ramw, buf[0]); bad = 1; }
    }
    printf("%s\n", bad ? "FAIL" : "ok");
    return bad;
}
EOF2
	$CC -O1 -w -I"$w" -o "$w/h" "$w/h.c" && "$w/h" | tail -1 | grep -qx ok
}
run "$f" || { echo "FAIL: NULL-bin guard"; exit 1; }
if [ $mut = 1 ]; then
	t=$w/m.c; n=0; k=0
	for s in 's/    if (!bin)$/    if (0)/' \
		's/        return system_reg_write(ack, 1);$/        return 0;/' \
		's/        return system_reg_write(ack, 1);$/        return system_reg_write(ack + 4, 1);/' \
		's/    if (!bin)$/    if (!bin \&\& sec)/'; do
		n=$((n + 1)); sed "$s" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "mutant $n did not apply: $s"; exit 1; fi
		run "$t" 2>/dev/null && { echo "mutant $n survived: $s"; exit 1; }
		k=$((k + 1))
	done
	echo "mutants: $k/$n killed"
fi
echo "check_t40_gsm_null_1626: ok"
