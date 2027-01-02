#!/bin/sh
# check_t31_plus_0102.sh: T31 day / night proposal (#1162, dn_vis=2) and gamma toe (#1163, gamma_ev_toe), one
# flicker period held (#1161, antiflicker_auto=4): host tests,
# mutants that must be noticed, wiring and defaults.
cd "$(dirname "$0")" || exit 2
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; fail=0
run() { mkdir -p "$W/$2/tests"; ln -sfn "$1" "$W/$2/driver"; cp "$3" "$W/$2/tests/"; $CC -O2 -Wall -Wextra -Werror -o "$W/$2/t" "$W/$2/tests/$3" -lm || return 2; "$W/$2/t" > "$W/$2/out" 2>&1; }
for t in t31_dn_decide_1162_host.c t31_gamma_toe_1163_host.c t31_flicker_hold_1161_host.c; do run "$(pwd)/../driver" "r$t" "$t"; r=$?; tail -3 "$W/r$t/out"; [ $r = 0 ] || fail=1; done
n=0
while IFS='|' read -r t h expr; do
	n=$((n + 1)); mkdir -p "$W/d$n/common"; cp ../driver/common/tx_isp_dn_decide.h ../driver/common/tx_isp_gamma_plus.h ../driver/common/tx_isp_flicker_hold.h "$W/d$n/common/"
	sed -i "$expr" "$W/d$n/common/$h"; cmp -s "../driver/common/$h" "$W/d$n/common/$h" && { echo "mutant $n did not apply"; fail=1; continue; }
	run "$W/d$n" "m$n" "$t"; [ $? = 1 ] && echo "mutant $n noticed" || { echo "mutant $n NOT noticed"; fail=1; }
done <<'M'
t31_dn_decide_1162_host.c|tx_isp_dn_decide.h|s/st->eff = luma >= ref ? ev : .*/st->eff = luma >= ref ? ev : ev;/
t31_dn_decide_1162_host.c|tx_isp_dn_decide.h|s/vis = st->share ? .*/vis = st->eff;/
t31_dn_decide_1162_host.c|tx_isp_dn_decide.h|s/st->hold \* 2 : 8/1 : 1/
t31_dn_decide_1162_host.c|tx_isp_dn_decide.h|s/300000, 100000/120000, 110000/
t31_gamma_toe_1163_host.c|tx_isp_gamma_plus.h|s/unsigned int w = i < toe ? .*/unsigned int w = s;/
t31_flicker_hold_1161_host.c|tx_isp_flicker_hold.h|s/leave = enter + enter \/ 6/leave = enter * 4096/;s/excess <= enter/excess <= enter * 4096/
t31_flicker_hold_1161_host.c|tx_isp_flicker_hold.h|s/h->factor \* 2 : 8/1 : 1/
t31_flicker_hold_1161_host.c|tx_isp_flicker_hold.h|s/h->run >= wait \* h->factor/0/
M
T=../driver/t31/tx_isp_tuning.c
g() { grep -q -- "$1" $T || { echo "missing: $1"; fail=1; }; }
g '	if (dn_vis == 2) {'; g '        gain_mode = ae_flicker_auto_run == 2;'; g '        ae_flicker_auto_run = 2;'; g '        data_a0df8 = 1;'; g 'static unsigned int gamma_ev_toe OIMP_GAM_BSS;'; g 'tx_isp_gamma_plus_lut_toe(&gamma_plus_st, tiziano_gamma_lut_now, 0,'
[ "$(grep -c 'dn_dec_st\.night' $T)" = 1 ] || { echo "dn_vis_night must only be shown, not acted on"; fail=1; }
[ $fail = 0 ] && echo "check_t31_plus_0102: PASS" || { echo "check_t31_plus_0102: FAIL"; exit 1; }
