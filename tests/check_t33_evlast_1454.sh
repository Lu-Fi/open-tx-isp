#!/bin/sh
# check_t33_evlast_1454.sh [driver]   (Lu-Fi/openimp#1454)
# The T33 AE / AWB glue must invalidate the tgain / EV gates when the blocks are rebuilt (attach), and must not
# keep a private last-gain word next to the gate; the behaviour itself is tested by t33_evlast_host.c.
d=${1:-$(dirname "$0")/../driver}
ae=$d/t33/tx_isp_t33_aec.c; aw=$d/t33/tx_isp_t33_awbc.c
for f in "$ae" "$aw" "$d/t32/tx_isp_t33_evlast.h" "$d/t32/tx_isp_t32_tisp.c"; do [ -f "$f" ] || { echo "check_t33_evlast_1454: missing $f" >&2; exit 2; }; done
fail=0
body() { awk -v s="$2" 'index($0, s) == 1 {on = 1} on {print} on && /^}/ {exit}' "$1"; }
for p in "$ae:int t33_aec_attach(" "$aw:int t33_awbc_attach("; do
	f=${p%%:*}; fn=${p#*:}
	body "$f" "$fn" | grep -A1 'if (!t33_tgain_keep)$' | grep -q 't33_evlast_reset(&evl);' ||
		{ echo "check_t33_evlast_1454: $fn does not reset the gates (default tgain_keep 0)"; fail=1; }
done
for f in "$ae" "$aw"; do
	grep -v '^[[:space:]]*/\?\*' "$f" | sed 's,/\*.*\*/,,' | grep -q 'tgain_old\|ev_last' &&
		{ echo "check_t33_evlast_1454: $f keeps its own tgain_old / ev_last"; fail=1; }
done
body "$ae" 'static void drv_event_run(' | grep -q 't33_evlast_tgain(&evl, ev\[4\], ev\[5\])' ||
	{ echo "check_t33_evlast_1454: event 4 does not go through the gate"; fail=1; }
body "$aw" 'void t33_awbc_ae_event(' | grep -q 't33_evlast_tgain(&evl, value, extra)' ||
	{ echo "check_t33_evlast_1454: AWB event 4 does not go through the gate"; fail=1; }
grep -q '^unsigned int t33_tgain_keep;$' "$ae" || { echo "check_t33_evlast_1454: tgain_keep must default to 0"; fail=1; }
# T32 (same class): the per-frame path must not start a stream with last_tgain = 0 (= 1x seen)
t32=$d/t32/tx_isp_t32_tisp.c
body "$t32" 'void t32_pf_start(' | grep -q 'pf.last_tgain\[0\] = T32_PF_TGAIN_NONE;' ||
	{ echo "check_t33_evlast_1454: T32 t32_pf_start does not invalidate last_tgain"; fail=1; }
grep -q '^#define T32_PF_TGAIN_NONE	0xffffffffU' "$t32" || { echo "check_t33_evlast_1454: T32_PF_TGAIN_NONE must be 0xffffffff"; fail=1; }
# behaviour: the gate model (outputs *.checked are git-ignored); the vendor gate (-DOLD_GATE) must leave the blocks at 0x10000
t=$(dirname "$0"); cc=${CC:-cc}
if "$cc" -O1 -Wall -Wextra -Werror -I"$d/t32" "$t/t33_evlast_host.c" -o "$t/t33_evlast_host.checked"; then
	"$t/t33_evlast_host.checked" || fail=1
else
	echo "check_t33_evlast_1454: t33_evlast_host.c does not build"; fail=1
fi
if "$cc" -O1 -DOLD_GATE -I"$d/t32" "$t/t33_evlast_host.c" -o "$t/t33_evlast_old.checked"; then
	n=$("$t/t33_evlast_old.checked" | grep -c 'blocks at 0x10000')
	[ "$n" = 4 ] || { echo "check_t33_evlast_1454: the vendor gate model must leave the blocks at the init gain in 4 cases, got $n"; fail=1; }
else
	echo "check_t33_evlast_1454: t33_evlast_host.c -DOLD_GATE does not build"; fail=1
fi
[ $fail -eq 0 ] && echo "check_t33_evlast_1454: ok"
exit $fail
