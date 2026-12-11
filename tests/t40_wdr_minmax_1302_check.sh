#!/bin/sh
# openimp #1302: tisp_wdr_minFun/maxFun/absfun (T40) compute min / max / |a-b| like the vendor tx-isp-t40.ko
# (0x39e10 slt+movz, 0x39e20 slt+movz, 0x39dac sltu+subu). Cuts the three functions out of the lifted unit and
# compares them with a model of the vendor instruction sequences over edge values. --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t40/tx_isp_t40_recovered.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
run() {
	for f in tisp_wdr_absfun tisp_wdr_minFun tisp_wdr_maxFun; do
		awk -v f="$f" '$0 ~ "^int32_t "f"\\(" && !/;/ {p=1} p {print} p && /^}/ {exit}' "$1"
	done > $T/fn.inc
	[ "$(grep -c '^int32_t tisp_wdr' $T/fn.inc)" = 3 ] || { echo "FAIL: functions not found"; return 1; }
	cat > $T/t.c <<'EOC'
#include <stdint.h>
#include <stdio.h>
#include "fn.inc"
static int32_t v_min(uint32_t a0, uint32_t a1) { uint32_t v0 = (int32_t)a1 < (int32_t)a0; if (!v0) a1 = a0; return (int32_t)a1; }
static int32_t v_max(uint32_t a0, uint32_t a1) { uint32_t v0 = (int32_t)a0 < (int32_t)a1; if (!v0) a1 = a0; return (int32_t)a1; }
static int32_t v_abs(uint32_t a0, uint32_t a1) { uint32_t v0 = a1 - a0; if (a1 < a0) v0 = a0 - a1; return (int32_t)v0; }
int main(void)
{
	static const uint32_t e[] = {0, 1, 2, 7, 0x7fffffff, 0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu, 1000, 0xfffffc18u};
	unsigned i, j, bad = 0, n = sizeof(e) / sizeof(e[0]);
	for (i = 0; i < n; i++)
		for (j = 0; j < n; j++) {
			if (tisp_wdr_minFun(e[i], e[j]) != v_min(e[i], e[j])) bad++;
			if (tisp_wdr_maxFun(e[i], e[j]) != v_max(e[i], e[j])) bad++;
			if (tisp_wdr_absfun(e[i], e[j]) != v_abs(e[i], e[j])) bad++;
		}
	if (tisp_wdr_minFun(1, 1) != 1) bad++;
	printf("t40_wdr_minmax_1302: %s (%u mismatches)\n", bad ? "FAIL" : "PASS", bad);
	return bad != 0;
}
EOC
	gcc -O1 -w -I$T -o $T/t $T/t.c && $T/t
}
if [ "$1" = "--mutate" ]; then
	for m in 's/return rhs < lhs ? rhs : lhs;/return lhs;/' 's/return lhs < rhs ? rhs : lhs;/return 0;/' 's/rhs < lhs ? lhs - rhs : rhs - lhs/rhs - lhs/'; do
		sed "$m" $SRC > $T/mut.c
		if run $T/mut.c >/dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
	done
	echo "t40_wdr_minmax_1302: 3/3 mutations killed"
else
	run $SRC
fi
