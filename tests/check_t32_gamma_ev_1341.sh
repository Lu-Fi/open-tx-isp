#!/bin/sh
# check_t32_gamma_ev_1341.sh [driver] [--mutate]   (Lu-Fi/openimp#1341)
# T32: the vendor tisp_gamma_ev_update is wired in the EV dispatch (t32_ctup_ev -> t32_pf_gamma_ev), the plus law is
# off by default (all strengths 255), a user curve stops it, the unit is in the Kbuild.
d=${1:-$(dirname "$0")/../driver}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t32/tx_isp_t32_ctup.c '/case T32_LEV_GAMMA:/d' no-case
	mut t32/tx_isp_t32_ctup.c 's/t32_pf_gamma_ev(ch/t32_pf_gamma_evx(ch/' call
	mut t32/tx_isp_t32_tisp.c '/tx_isp_gamma_plus_fix(&t32_gamma_plus_st)/d' fix
	mut t32/tx_isp_t32_tisp.c 's/t32_gamma_ev_update(pf.gamma, lo, hi);/(void)0;/' vendor
	mut t32/tx_isp_t32_gamma_plus.c 's/STR_INIT;/STR_INIT; \/\/ x/;s/TX_ISP_GAMMA_PLUS_STR_INIT/{ 200, 255, 255, 255, 255, 255, 255, 255, 255, 255 }/' default
	mut t32/Kbuild 's/tx_isp_t32_gamma_plus.o//' kbuild
	[ $bad -eq 0 ] && echo "check_t32_gamma_ev_1341: mutations caught"
	exit $bad
fi
fail=0
no() { echo "check_t32_gamma_ev_1341: $1"; fail=1; }
for f in t32/tx_isp_t32_ctup.c t32/tx_isp_t32_tisp.c t32/tx_isp_t32_gamma_plus.c t32/tx_isp_t32_gamma_plus.h t32/Kbuild t32/tx_isp_t32_blkrest.h; do [ -f "$d/$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q 'case T32_LEV_GAMMA:' "$d/t32/tx_isp_t32_ctup.c" || no "dispatch has no gamma case"
grep -q 't32_pf_gamma_ev(ch, (u32)ev, (u32)(ev >> 32))' "$d/t32/tx_isp_t32_ctup.c" || no "gamma case does not call t32_pf_gamma_ev"
grep -q 'ops->ev_update(T32_LEV_GAMMA, ch, ev, 0, 0);' "$d/t32/tx_isp_t32_blkrest.h" || no "vendor dispatch order changed"
grep -q 't32_gamma_ev_update(pf.gamma, lo, hi)' "$d/t32/tx_isp_t32_tisp.c" || no "vendor update not called"
grep -q 'tx_isp_gamma_plus_fix(&t32_gamma_plus_st)' "$d/t32/tx_isp_t32_tisp.c" || no "user curve does not stop the law"
grep -q 'STR_INIT;' "$d/t32/tx_isp_t32_gamma_plus.c" && grep -q 'TX_ISP_GAMMA_PLUS_STR_INIT' "$d/t32/tx_isp_t32_gamma_plus.c" || no "default strengths are not all 255"
grep -q 'tx_isp_t32_gamma_plus.o' "$d/t32/Kbuild" || no "Kbuild"
[ $fail -eq 0 ] && echo "check_t32_gamma_ev_1341: ok"
exit $fail
