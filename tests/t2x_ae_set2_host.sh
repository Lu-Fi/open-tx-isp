#!/bin/sh
# openimp #1157: build t2x_ae_set2_host.c with the lifted stock tisp_ae_tune (+ fix_point helpers) of the T23 AE lift
set -e
cd "$(dirname "$0")"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
INC=../driver/t23/tx_isp_t23_ae_oem.inc
# guard: the set-2 hooks stay at their stock sites (a regenerated lift or a later edit must keep them)
need() { [ "$(grep -cF "$2" "$1")" = "${3:-1}" ] || { echo "FAIL: $1 lacks '$2' (openimp #1157)"; exit 1; }; }
need $INC 't23_ae_speed_tune(arg[40], T23_AE_VA(&step_fall), T23_AE_VA(&step_rise), boost, T23_AE_VA(stk), dfk0);'
need $INC 't23_ae_speed_floor(q, &f_hi, &f_lo);'
need ../driver/t23/audit/dolift_ae.py "t23_ae_speed_floor(r_s0, &r_s4, &r_t0);"
need ../driver/t21/tx_isp_t21_adr_oem.inc 't21_ae_speed_tune(arg[18], T21_VA(&step_fall), T21_VA(&step_rise), boost, T21_VA(stk));'
need ../driver/t21/tx_isp_t21_adr_oem.inc 't21_ae_speed_floor(q, &f_hi, &f_lo);'
need ../driver/t40/tx_isp_t40_ae_target.h 'T40_AET_UP_BOOST(s, p->af[0])'
need ../driver/t40/tx_isp_t40_recovered.c 't40_ae_speed_run = mode;'
need ../driver/t41/tx_isp_t41_vae.h 'if (mode == TX_ISP_AE_SPEED_FAST)'
: > "$T/lifted.inc"
for f in LA_fix_point_mult2_32 LA_fix_point_mult3_32 LA_fix_point_div_32 LA_tisp_ae_tune; do
	echo "static uint64_t $f(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);" >> "$T/lifted.inc"
done
for f in LA_fix_point_mult2_32 LA_fix_point_mult3_32 LA_fix_point_div_32 LA_tisp_ae_tune; do
	awk -v n="$f" 'index($0, "static noinline uint64_t " n "(uint32_t r_a0") == 1 { p = 1 }
		$0 == "static noinline uint64_t" { h = 1; next }	# readable form: the name starts the next line
		h && index($0, n "(uint32_t ") == 1 { printf "static noinline uint64_t "; p = 1 } { h = 0 }
		p { print } p && /^}/ { exit }' \
		"$INC" >> "$T/lifted.inc"
done
[ "$(grep -c '^static noinline uint64_t LA_' "$T/lifted.inc")" = 4 ] || { echo "FAIL: lifted functions not found in $INC"; exit 1; }
${CC:-cc} -O1 -Wall -Wno-unused-but-set-variable -Wno-unused-variable -no-pie -pthread -DLIFTED_INC="\"$T/lifted.inc\"" \
	t2x_ae_set2_host.c -o "$T/t" && "$T/t"
