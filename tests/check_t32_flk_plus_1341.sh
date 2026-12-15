#!/bin/sh
# check_t32_flk_plus_1341.sh [driver] [--mutate]   (Lu-Fi/openimp#1341)
# oimp_flicker_plus on T32 / T33: both switches default 0 (vendor), the detector runs after tisp_ae_weight_mean on both
# AE chains, the AUTO word goes through the AF mode of both t32_aev_core callers, both AE units include the plugin.
d=${1:-$(dirname "$0")/../driver}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0; n=0
	mut() { # file sed-expr
		t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; n=$((n + 1))
		sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $n ($1) not caught"; bad=1; }; rm -rf "$t"
	}
	mut t32/tx_isp_t32_flkplus.c 's/^int t32_ae_flicker_detect;/int t32_ae_flicker_detect = 1;/'
	mut t32/tx_isp_t32_flkplus.c 's/^int t32_antiflicker_auto;/int t32_antiflicker_auto = 1;/'
	mut t32/tx_isp_t32_flkplus.h 's/(ACCESS_ONCE(t32_flk_auto_run) ? 0U : (u32)(m))/(u32)(m)/'
	mut t32/tx_isp_t32_flkplus.h 's/(ch) == 0 \&\& //'
	mut t32/tx_isp_t32_aev.h 's/T32_FLK_AFMODE(t32_st16(tune, T32_AEA_T_AFMODE))/t32_st16(tune, T32_AEA_T_AFMODE)/'
	mut t32/tx_isp_t32_aev.h 's/T32_FLK_AFMODE(t32_st16(tune, 2922))/t32_st16(tune, 2922)/'
	mut t32/tx_isp_t32_aechain.h '/T32_FLK_FRAME(ch, a->b.T, a->b.D);/d'
	mut t32/tx_isp_t33_aealg.h '/T32_FLK_FRAME(ch, a->b.T, a->b.D);/d'
	mut t32/tx_isp_t32_ae.c '/tx_isp_t32_flkplus.h/d'
	mut t33/tx_isp_t33_aec.c '/tx_isp_t32_flkplus.h/d'
	mut t32/tx_isp_t32_flkplus.h 's/D) + 10856/D) + 10852/'
	mut t33/Kbuild 's/tx_isp_t33_flkplus.o/tx_isp_t33_dn_vis.o/'
	mut t32/tx_isp_t32_flkplus.c 's/!blind && tx_isp_flicker_auto_short/tx_isp_flicker_auto_short/'
	[ $bad -eq 0 ] && echo "check_t32_flk_plus_1341: $n mutations caught"
	exit $bad
fi
fail=0
no() { echo "check_t32_flk_plus_1341: $1"; fail=1; }
h=$d/t32/tx_isp_t32_flkplus.h
for f in "$h" "$d/t32/tx_isp_t32_flkplus.c" "$d/t33/tx_isp_t33_flkplus.c" "$d/t32/Kbuild" "$d/t33/Kbuild" "$d/t32/tx_isp_t32_aev.h" "$d/t32/tx_isp_t32_aechain.h" "$d/t32/tx_isp_t33_aealg.h" "$d/t32/tx_isp_t32_ae.c" "$d/t33/tx_isp_t33_aec.c"; do [ -f "$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q '^int t32_ae_flicker_detect;$' "$d/t32/tx_isp_t32_flkplus.c" || no "ae_flicker_detect default is not 0 (vendor)"
grep -q '^int t32_antiflicker_auto;$' "$d/t32/tx_isp_t32_flkplus.c" || no "antiflicker_auto default is not 0 (vendor)"
grep -q '^int t32_flk_auto_run;$' "$d/t32/tx_isp_t32_flkplus.c" || no "AUTO run word default is not 0"
grep -q 'define T32_FLK_AFMODE(m) (ACCESS_ONCE(t32_flk_auto_run) ? 0U : (u32)(m))' "$h" || no "AF mode hook"
grep -q '(ch) == 0 && (ACCESS_ONCE(t32_ae_flicker_detect)' "$h" || no "detector not limited to channel 0 / the switches"
grep -q '(D) + 10856' "$h" || no "zone sample is not D + 10856 (the vendor weight_mean store)"
grep -q 'T32_FLK_AFMODE(t32_st16(tune, T32_AEA_T_AFMODE))' "$d/t32/tx_isp_t32_aev.h" || no "api_ev_alloc_calc AF mode not gated"
grep -q 'T32_FLK_AFMODE(t32_st16(tune, 2922))' "$d/t32/tx_isp_t32_aev.h" || no "ev_alloc_calc AF mode not gated"
grep -q '^#define T32_FLK_AFMODE(m) (m)$' "$d/t32/tx_isp_t32_aev.h" || no "empty default hook (vendor) missing"
grep -q 'T32_FLK_FRAME(ch, a->b.T, a->b.D);' "$d/t32/tx_isp_t32_aechain.h" || no "T32 detector call"
grep -q 'T32_FLK_FRAME(ch, a->b.T, a->b.D);' "$d/t32/tx_isp_t33_aealg.h" || no "T33 detector call"
grep -q '#include "tx_isp_t32_flkplus.h"' "$d/t32/tx_isp_t32_ae.c" || no "T32 AE unit does not include the plugin"
grep -q '#include "tx_isp_t32_flkplus.h"' "$d/t33/tx_isp_t33_aec.c" || no "T33 AE unit does not include the plugin"
grep -q 'tx_isp_t32_flkplus.o' "$d/t32/Kbuild" || no "T32 Kbuild"
grep -q 'tx_isp_t33_flkplus.o' "$d/t33/Kbuild" || no "T33 Kbuild"
grep -q 'ACCESS_ONCE(t32_flk_auto_run) = !blind && tx_isp_flicker_auto_short(&t32_flk, au);' "$d/t32/tx_isp_t32_flkplus.c" || no "AUTO run word not from the detector"
[ $fail -eq 0 ] && echo "check_t32_flk_plus_1341: ok"
exit $fail
