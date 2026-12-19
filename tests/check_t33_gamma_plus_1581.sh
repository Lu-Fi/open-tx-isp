#!/bin/sh
# check_t33_gamma_plus_1581.sh [driver] [--mutate]   (Lu-Fi/openimp#1581)
# T33 oimp_gamma_plus: the host test (default = vendor block untouched, armed law) on the given driver tree, the hook
# in t33_gamma_ev_upd falls back to the vendor tisp_gamma_ev_update, a user curve stops the law, the shared
# parameter unit is in the T33 Kbuild with all strengths 255 by default.
d=${1:-$(dirname "$0")/../driver}
here=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t32/tx_isp_t32_hw.c '/tx_isp_gamma_plus_fix(&t32_gamma_plus_st);/d' fix
	mut t32/tx_isp_t32_hw.c 's/if (r == 2)$/if (r == 3)/' vendor
	mut t32/tx_isp_t32_hw.c 's/r = t33_gamma_plus_ev_update(0,/r = 2; (void)t33_gamma_plus_ev_update; if (0) t33_gamma_plus_ev_update(0,/' hook
	mut t32/tx_isp_t33_gamma_plus.h 's/ || cp\[0\] == (u8)p->cur))/))/' switch
	mut t32/tx_isp_t33_gamma_plus.h 's/return p->set \&\& p->cur != 255;/return 0;/' armed
	mut t32/tx_isp_t33_gamma_plus.h 's/^\tip\[1\] = hi;/\tip[1] = 0;/' ip
	mut t32/tx_isp_t32_gamma_plus.c 's/STR_INIT;/STR_INIT; \/\/ x/;s/TX_ISP_GAMMA_PLUS_STR_INIT/{ 200, 255, 255, 255, 255, 255, 255, 255, 255, 255 }/' default
	mut t33/Kbuild 's/tx_isp_t33_gamma_plus.o//' kbuild
	[ $bad -eq 0 ] && echo "check_t33_gamma_plus_1581: mutations caught"
	exit $bad
fi
fail=0
no() { echo "check_t33_gamma_plus_1581: $1"; fail=1; }
for f in t32/tx_isp_t32_hw.c t32/tx_isp_t33_gamma_plus.h t32/tx_isp_t32_gamma_plus.c t33/tx_isp_t33_gamma_plus.c t33/Kbuild; do [ -f "$d/$f" ] || { echo "missing $f" >&2; exit 2; }; done
b=$(mktemp)
$CC -O1 -Wall -Wextra -Werror -I"$d/t32" "$here/t33_gamma_plus_1581_host.c" -o "$b" 2>/dev/null && "$b" >/dev/null || no "host test"
rm -f "$b"
grep -q 'r = t33_gamma_plus_ev_update(0, t33_gamma_v' "$d/t32/tx_isp_t32_hw.c" || no "EV hook missing"
grep -q '^	if (r == 2)$' "$d/t32/tx_isp_t32_hw.c" && grep -q 'r = t33_gv_ev_update(0, t33_gamma_v' "$d/t32/tx_isp_t32_hw.c" || no "vendor update not the fallback"
grep -q 'tx_isp_gamma_plus_fix(&t32_gamma_plus_st);' "$d/t32/tx_isp_t32_hw.c" || no "user curve does not stop the law"
grep -q 'STR_INIT;' "$d/t32/tx_isp_t32_gamma_plus.c" && grep -q 'TX_ISP_GAMMA_PLUS_STR_INIT' "$d/t32/tx_isp_t32_gamma_plus.c" || no "default strengths are not all 255"
grep -q 'tx_isp_t33_gamma_plus.o' "$d/t33/Kbuild" || no "Kbuild"
[ $fail -eq 0 ] && echo "check_t33_gamma_plus_1581: ok"
exit $fail
