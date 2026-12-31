#!/bin/sh
# check_t40_lsc_dn_2564.sh [--mutate] [driver/t40]   (openimp #2564)
# The LSC mesh of a T40 day/night switch is built at the stored colour temperature and gain like stock
# tisp_lsc_dn_params_refresh (tx-isp-t40.ko 0x38350): host run of the real tx_isp_t40_lsc_lit.inc against the frozen register
# writes of the stock function (tools/ko_emu/oracle_t40_lsc_dn_2564.py, 32 cases).  The CT is followed at night too.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd) || exit 2; n=check_t40_lsc_dn_2564
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
check() {
	awk '/^static void t40_vawb_ct_follow_ct\(u32 ct\)$/{p=1} p{print} p&&/^}/{exit}' "$2" > "$W/ct.h"
	${CC:-cc} -O1 -w -I"$W" -DLSC_INC="\"$1\"" "$H/t40_lsc_dn_2564_host.c" -o "$W/t" || { echo "$n: host build failed"; return 2; }
	timeout 60 "$W/t" "$H/t40_lsc_dn_2564_vendor.txt"
}
check "$d/tx_isp_t40_lsc_lit.inc" "$d/tx_isp_t40_vawb.h" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$d/tx_isp_t40_lsc_lit.inc" > "$W/m.inc"; cmp -s "$d/tx_isp_t40_lsc_lit.inc" "$W/m.inc" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.inc" "$d/tx_isp_t40_vawb.h" > /dev/null 2>&1; [ $? = 1 ] || { echo "$n: mutant not caught: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/^		ct = b->last_ct;/		;/
s/^		gain = b->last_gain;/		;/
s/^	b->loaded = true;/	;/
s/^	(void)lsc_lit_interp_by_ct(bank, ct, 1);/	(void)lsc_lit_interp_by_ct(bank, ct, 0);/
s/^	(void)lsc_lit_interp_by_gain(bank, gain, 1);/	(void)lsc_lit_interp_by_gain(bank, gain, 0);/
s/^	regtrace_lsc_lit_ct_now = ct;/	regtrace_lsc_lit_ct_now = regtrace_lsc_lit_ct;/
M
	sed 's/^	t40_vawb_ct = ct;/	if (READ_ONCE(regtrace_running_mode)) return;\n&/' "$d/tx_isp_t40_vawb.h" > "$W/m.h"; cmp -s "$d/tx_isp_t40_vawb.h" "$W/m.h" && { echo "$n: mutation did not apply: CT follow by day only"; exit 1; }
	check "$d/tx_isp_t40_lsc_lit.inc" "$W/m.h" > /dev/null 2>&1; [ $? = 1 ] || { echo "$n: mutant not caught: CT follow by day only"; exit 1; }
	k=$((k + 1))
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
