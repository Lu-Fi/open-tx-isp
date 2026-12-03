#!/bin/sh
# check_flicker_plus_1161.sh [repo]   (Lu-Fi/openimp#1161, oimp_flicker_plus)
# Off must stay the vendor path on T31 / T23 / T21: both switches have no initialiser (0), the AE hooks only run the
# detector / the AUTO word when a switch is set (or to clear the state once after it was set), the T31 split takes
# gain mode 0 only through the AUTO gate, and the new state lives in its own sections (check-soc: only the hooked
# functions change).  Guard against a later edit that defaults a switch on or calls the detector unconditionally.
R=${1:-$(dirname "$0")/..}; fail=0
chk() { grep -q -- "$2" "$R/$1" || { echo "FAIL $1: missing: $2"; fail=1; }; }
nochk() { ! grep -q -- "$2" "$R/$1" || { echo "FAIL $1: must not contain: $2"; fail=1; }; }
T31=driver/t31/tx_isp_tuning.c; T21=driver/t21/tx_isp_t21_recovered.c; T23=driver/t23/tx_isp_t23_ae_oem_glue.inc
chk $T31 'static int ae_flicker_detect OIMP_FLK_BSS;'
chk $T31 'static int antiflicker_auto OIMP_FLK_BSS;'
chk $T31 'static struct tx_isp_flicker ae_flicker_st OIMP_FLK_BSS;'
chk $T31 'ACCESS_ONCE(ae_flicker_detect) || au, ACCESS_ONCE(antiflicker_auto_hold));'
chk $T31 'blind = au && tx_isp_flicker_blind(ae_flicker_mains, ae_flicker_fps_num, ae_flicker_fps_den);'
chk $T31 '    if (ae_flicker_auto_run)'
chk $T31 '    t31_flicker_frame(zones, _ae_parameter.data\[1\] \* _ae_parameter.data\[3\]);'
chk $T21 'static int t21_ae_flicker_detect OIMP_FLK_BSS;'
chk $T21 'static int t21_antiflicker_auto OIMP_FLK_BSS;'
chk $T21 'if (ACCESS_ONCE(t21_ae_flicker_detect) || ACCESS_ONCE(t21_antiflicker_auto) || t21_flk.on)'
chk $T23 'static int t23_ae_flicker_detect OIMP_FLK_BSS;'
chk $T23 'static int t23_antiflicker_auto OIMP_FLK_BSS;'
chk $T23 'if (ACCESS_ONCE(t23_ae_flicker_detect) || ACCESS_ONCE(t23_antiflicker_auto) || t23_flk.on)'
for f in $T31 $T21 $T23; do
	nochk $f 'ae_flicker_detect\( OIMP_FLK_BSS\)\? = [1-9]'
	nochk $f 'antiflicker_auto\( OIMP_FLK_BSS\)\? = [1-9]'
done
# the vendor detector's parameters (T41 tisp_ae_init: 20, 30, 14, 5)
chk driver/common/tx_isp_flicker.h '#define TX_ISP_FLK_PARA_INIT	{ 20, 30, 14, 5 }'
[ $fail = 0 ] && echo "check_flicker_plus_1161: PASS" || { echo "check_flicker_plus_1161: FAIL"; exit 1; }
