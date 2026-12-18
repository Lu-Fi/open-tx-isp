#!/bin/sh
# check_t32_ae_speed_1351.sh [driver/t32] [--mutate]   (Lu-Fi/openimp#1351)
# T32 ae_speed 1 / 2 / 4 = bin words + latency-compensated luma while the exposure rises: default ae_speed 0, the
# predictor hook sits before t32_ae_tune in the T32 chain, sets 1 / 4 keep the bin words on T32 (T33 unchanged), only a
# rising exposure is predicted, lat default 3 and clamped, ae_speed_runs / ae_speed_trips exposed, the hunting guard used.
d=${1:-$(dirname "$0")/../driver/t32}
. "$(dirname "$0")/lib_mutant.sh"
h=$d/tx_isp_t32_aespeed.h; c=$d/tx_isp_t32_aechain.h
if [ "$2" = --mutate ]; then
	self=$0; bad=0; n=0
	for m in 's/if (x_now <= x_eff)/if (0)/' 's/T32AES = 3;/T32AES = 0;/' '/^\tif (mode == 1 || mode == TX_ISP_AE_SPEED_LATCOMP)$/{N;d}' \
		 's/module_param_named(ae_speed_runs/module_param_named(ae_speed_runz/' 's/tx_isp_ae_speed_guard_mode(&s->g, mode)/1/' \
		 's/lat > 8 ? 8 : lat/lat/'; do
		t=$(mktemp -d); cp -r "$d" "$t"/t32; n=$((n + 1))
		mut_sed_i "$m" "$t/t32/tx_isp_t32_aespeed.h" || { echo "mutation $n stale: $m"; rm -rf "$t"; exit 1; }
		sh "$self" "$t/t32" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $n not caught: $m"; bad=1; }; rm -rf "$t"
	done
	t=$(mktemp -d); cp -r "$d" "$t"/t32; mut_sed_i '/T32_AE_SPEED_PREDICT(ch, a->b.T, a->b.B, &mean)/d' "$t/t32/tx_isp_t32_aechain.h" || { echo "hook mutation stale"; exit 1; }
	sh "$self" "$t/t32" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation hook not caught"; bad=1; }; rm -rf "$t"
	[ $bad -eq 0 ] && echo "check_t32_ae_speed_1351: mutations caught"; exit $bad
fi
fail=0; no() { echo "check_t32_ae_speed_1351: $1"; fail=1; }
[ -f "$h" ] && [ -f "$c" ] || { echo "missing $h / $c" >&2; exit 2; }
grep -q 'static int t32_ae_speed_mode T32AES;' "$h" || no "ae_speed default is not 0"
grep -q 'static unsigned int t32_ae_speed_lat T32AES = 3;' "$h" || no "ae_speed_lat default is not 3"
grep -q 'lat = lat < 1 ? 1 : lat > 8 ? 8 : lat;' "$h" || no "ae_speed_lat not clamped to 1..8"
grep -q 'if (x_now <= x_eff)' "$h" || no "falls / steady state are predicted (must be the stock law)"
grep -q 'tx_isp_ae_speed_guard_mode(&s->g, mode)' "$h" || no "hunting guard not used"
grep -q 'module_param_named(ae_speed_runs, t32_ae_speed_runs' "$h" || no "ae_speed_runs missing"
grep -q 'module_param_named(ae_speed_trips' "$h" || no "ae_speed_trips missing"
awk '/^#ifndef TX_ISP_T33/{t=1} /^#endif/{t=0} t && /mode == 1 \|\| mode == TX_ISP_AE_SPEED_LATCOMP/{f=1} END{exit !f}' "$h" || no "T32 sets 1 / 4 still write the T31 words"
grep -q 'T32_AE_SPEED_PREDICT(ch, a->b.T, a->b.B, &mean);' "$c" || no "predictor hook missing in the T32 chain"
awk '/T32_AE_SPEED_PREDICT\(ch, a->b.T/{p=NR} /return t32_ae_tune\(a->b.T/{if (p && NR == p + 1) f=1} END{exit !f}' "$c" || no "hook not right before t32_ae_tune"
[ $fail -eq 0 ] && echo "check_t32_ae_speed_1351: ok"; exit $fail
