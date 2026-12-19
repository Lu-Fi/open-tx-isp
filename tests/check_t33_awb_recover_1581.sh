#!/bin/sh
# check_t33_awb_recover_1581.sh [driver] [--mutate]   (Lu-Fi/openimp#1581)
# T33 awb_recover: the shared T32 rule (t32_awb_recover_step) on a synthetic state; with T33_IQ_BIN (a cv2005 PRJ008
# bin) also the outcome classifier t33_awb_lg_outcome against the numbered return sites of the vendor-layout
# t33_awbL_long on 3000 frames (every class must occur, 0 mismatches); the wiring in tx_isp_t33_awbc.c, default 0.
d=${1:-$(dirname "$0")/../driver}
here=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t32/tx_isp_t32_awb_plus.h 's/if (++\*cnt < n)/if (++*cnt <= n)/' count
	mut t32/tx_isp_t32_awb_plus.h 's/^#define T32_AWB_RECOVER_THR 24U$/#define T32_AWB_RECOVER_THR 23U/' thr
	mut t32/tx_isp_t32_awb_plus.h 's/\t\tst->lg_have = 0;/\t\tst->lg_calm = 0;/' restart
	mut t33/tx_isp_t33_awbc.c '/awbc_recover(s, &pre, o);/d' hook
	mut t33/tx_isp_t33_awbc.c '/^#define T33_AWBV_CT_RUNS t33_awb_ct_runs/d' ctruns
	mut t32/tx_isp_t32_awb_plus.c 's/^unsigned int awb_recover, awb_recover_fired;$/unsigned int awb_recover = 25, awb_recover_fired;/' default
	if [ -r "${T33_IQ_BIN:-}" ]; then
		mut t32/tx_isp_t33_awbalg.h 's/\telse if (p->w\[0\])$/\telse if (0)/' class4
		mut t32/tx_isp_t33_awbalg.h 's/\tif (T33_AWBV_CT_RUNS == p->runs) {/\tif (0) {/' still
		mut t32/tx_isp_t33_awbalg.h 's/\t\t\*path = 1;/\t\t*path = 2;/' calm
	else
		echo "check_t33_awb_recover_1581: classifier mutants SKIP (no T33_IQ_BIN)"
	fi
	[ $bad -eq 0 ] && echo "check_t33_awb_recover_1581: mutations caught"
	exit $bad
fi
d=$(cd "$d" && pwd)
fail=0
no() { echo "check_t33_awb_recover_1581: $1"; fail=1; }
for f in t32/tx_isp_t32_awb_plus.h t32/tx_isp_t32_awb_plus.c t32/tx_isp_t33_awbalg.h t32/tx_isp_t33_awbL.h t33/tx_isp_t33_awbc.c t33/Kbuild; do [ -f "$d/$f" ] || { echo "missing $f" >&2; exit 2; }; done
b=$(mktemp)
$CC -O1 -Wall -Wextra -Werror -I"$d/t32" "$here/t33_awb_recover_1581_host.c" -o "$b" 2>/dev/null && "$b" >/dev/null || no "rule host test"
if [ -r "${T33_IQ_BIN:-}" ]; then
	h="$d/t32/.awbL_ret_1581.h"
	awk '/^static inline void t33_awbL_long\(/{f=1} f&&/return;/{n++; sub(/return;/,"{ T33_AWBL_RET(" n "); return; }")} f&&/^}/{print "\tT33_AWBL_RET(" n+1 ");"; f=0} {print}' "$d/t32/tx_isp_t33_awbL.h" > "$h"
	[ "$(grep -c 'T33_AWBL_RET(' "$h")" = 8 ] || no "t33_awbL_long return sites changed (expected 7 returns + the end)"
	sed "s#\.\./driver/t32/#$d/t32/#g" "$here/tx_isp_t33_awb_test.c" > "$b.c"
	if $CC -O2 -std=c99 -Wall -Wextra -Werror -DT33_AWBL_RET_TRUTH='".awbL_ret_1581.h"' -I"$d/t32" "$b.c" -o "$b" 2>/dev/null; then
		T33_IQ_BIN=$T33_IQ_BIN "$b" > "$b.out" 2>&1 || no "classifier vs the vendor-layout return sites (tx_isp_t33_awb_test truth mode)"
		grep '^awb_recover outcome' "$b.out" | tail -1
	else
		no "truth build"
	fi
	rm -f "$h" "$b.c" "$b.out"
else
	echo "check_t33_awb_recover_1581: classifier truth run SKIP (no T33_IQ_BIN)"
fi
rm -f "$b"
grep -q 'awbc_recover(s, &pre, o);' "$d/t33/tx_isp_t33_awbc.c" && grep -q 't33_awb_lg_pre(&awbv, &pre);' "$d/t33/tx_isp_t33_awbc.c" || no "T33 hook missing"
grep -q '^#define T33_AWBV_CT_RUNS t33_awb_ct_runs' "$d/t33/tx_isp_t33_awbc.c" || no "ct_detect is not counted in the driver"
grep -q 'if (n && !refused)' "$d/t33/tx_isp_t33_awbc.c" || no "classifier runs with awb_recover=0"
[ "$(grep -c '^unsigned int awb_recover, awb_recover_fired;$' "$d/t32/tx_isp_t32_awb_plus.c")" = 2 ] || no "awb_recover default is not 0 on T32 and T33"
grep -q 'tx_isp_t33_awb_plus.o' "$d/t33/Kbuild" || no "Kbuild"
[ $fail -eq 0 ] && echo "check_t33_awb_recover_1581: ok"
exit $fail
