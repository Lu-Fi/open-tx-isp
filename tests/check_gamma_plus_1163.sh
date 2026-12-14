#!/bin/sh
# check_gamma_plus_1163.sh [repo]   (Lu-Fi/openimp#1163, oimp_gamma_plus)
# Default must stay the vendor gamma LUT on T31 / T23 / T21: all strengths 255 in the shared init, the writers fall
# back to the vendor LUT when the core returns NULL, the EV hooks are in place, a user curve (tisp_s_Gamma) fixes the
# gamma, and the new state lives in its own sections (check-soc: only the hooked functions change).
# Guard against a later edit that changes the default strengths or drops a hook.
R=${1:-$(dirname "$0")/..}; fail=0
chk() { grep -q -- "$2" "$R/$1" || { echo "FAIL $1: missing: $2"; fail=1; }; }
H=driver/common/tx_isp_gamma_plus.h
chk $H '	{ 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 }'
chk $H 'if (!st->set || s >= 255 || st->fixed || !linear)'
T31=driver/t31/tx_isp_tuning.c; T21=driver/t21/tx_isp_t21_recovered.c; T23=driver/t23/tx_isp_t23_core.c
chk $T31 'static unsigned int gamma_ev_str\[TX_ISP_GAMMA_PLUS_KNOTS\] OIMP_GAM_DATA = TX_ISP_GAMMA_PLUS_STR_INIT;'
chk $T31 'static struct tx_isp_gamma_plus gamma_plus_st OIMP_GAM_BSS;'
chk $T31 '    t31_gamma_plus_ev(ev, aux_ev);'
chk $T31 '			lut = tiziano_gamma_lut_now;'
chk $T31 '    tx_isp_gamma_plus_fix(&gamma_plus_st);'
chk $T21 'static unsigned int t21_gamma_ev_str\[TX_ISP_GAMMA_PLUS_KNOTS\] OIMP_GAM_DATA = TX_ISP_GAMMA_PLUS_STR_INIT;'
chk $T21 '	t21_gamma_plus_ev(ev, aux_ev);'
chk $T21 '	tx_isp_gamma_plus_fix(&t21_gamma_plus_st);'
chk $T21 't21_gamma_word(lut\[i\], lut\[i + 1\], t21_colorfx);'
chk $T23 'static unsigned int t23_gamma_ev_str\[TX_ISP_GAMMA_PLUS_KNOTS\] OIMP_GAM_DATA = TX_ISP_GAMMA_PLUS_STR_INIT;'
chk driver/t23/tx_isp_t23_ae_oem_glue.inc '	t23_gamma_plus_ev(q10, hi);'
chk driver/t23/tx_isp_t23_tuning_ext.inc '	tx_isp_gamma_plus_fix(&t23_gamma_plus_st);'
chk $T23 'pl = tx_isp_gamma_plus_lut(&t23_gamma_plus_st, (const void \*)lut, 0, lut == tiziano_gamma_lut, plus);'
# T23: the hook sits in the live t23x_gamma, after the curve was validated (an invalid curve must not stop the law) and
# before the curve is stored / programmed, exactly once
EXT=$R/driver/t23/tx_isp_t23_tuning_ext.inc; [ -n "$GP_EXT" ] && EXT=$GP_EXT
awk '/^static long t23x_gamma\(bool get/ { f = 1 } f { print } f && /^}/ { exit }' "$EXT" > /tmp/gp1163.$$
a=$(grep -n 't23x_gamma_valid(lut)' /tmp/gp1163.$$ | head -1 | cut -d: -f1)
b=$(grep -n 'tx_isp_gamma_plus_fix(&t23_gamma_plus_st)' /tmp/gp1163.$$ | head -1 | cut -d: -f1)
c=$(grep -n 't23x_tparams_put(T23X_TP_GAMMA' /tmp/gp1163.$$ | head -1 | cut -d: -f1)
n=$(grep -c 'tx_isp_gamma_plus_fix' /tmp/gp1163.$$); rm -f /tmp/gp1163.$$
{ [ -n "$a" ] && [ -n "$b" ] && [ -n "$c" ] && [ "$n" = 1 ] && [ "$a" -lt "$b" ] && [ "$b" -lt "$c" ]; } ||
	{ echo "FAIL t23x_gamma: gamma_plus_fix not exactly once between the curve check and the store (#1163)"; fail=1; }
# the core must build warning-free on its own
gcc -O1 -Wall -Wextra -Werror -fsyntax-only -x c "$R/$H" || fail=1
[ $fail = 0 ] && echo "check_gamma_plus_1163: PASS" || { echo "check_gamma_plus_1163: FAIL"; exit 1; }
