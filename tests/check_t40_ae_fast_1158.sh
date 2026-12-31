#!/bin/sh
# check_t40_ae_fast_1158.sh [driver] [--mutate]   (openimp #1127 / #1158)
# T40 ae_speed=4: closed-loop host test t40_ae_fast_host.c on the driver headers, and the wiring in
# tx_isp_t40_recovered.c (default 0, the stock step for every other value, stock words while the fast law runs).
here=$(cd "$(dirname "$0")" && pwd)
d=$here/../driver
[ -n "$1" ] && [ "$1" != --mutate ] && d=$1
if [ "$1" = --mutate ] || [ "$2" = --mutate ]; then
	bad=0
	n=0
	o=$(mktemp -d)
	mut() {
		n=$((n + 1))
		(
			t=$(mktemp -d)
			mkdir -p "$t/driver/t40"
			cp "$d/t40/tx_isp_t40_ae_fast.h" "$d/t40/tx_isp_t40_ae_target.h" "$d/t40/tx_isp_t40_ae_api.h" "$d/t40/tx_isp_t40_recovered.c" "$t/driver/t40/"
			sed -i "$2" "$t/driver/t40/$1"
			cmp -s "$d/t40/$1" "$t/driver/t40/$1" && echo "mutation $3 stale"
			sh "$0" "$t/driver" >/dev/null 2>&1
			[ $? -eq 1 ] || echo "mutation $3 not caught"
			rm -rf "$t"
		) >"$o/$n" &
		[ $((n % 8)) -eq 0 ] && wait
		return 0
	}
	sh "$0" "$d" >/dev/null || {
		echo "mutation base is red"
		exit 1
	}
	H=tx_isp_t40_ae_fast.h
	R=tx_isp_t40_recovered.c
	mut $H 's/first = lag ? lag - 1U : 0U;/first = 0U;/' window
	mut $H 's/^#define T40_AEF_SPAN\t4U/#define T40_AEF_SPAN\t2U/' span
	mut $H 's/aim = t40_aef_aim(evl, tgl, hi, luma, &tgt);/;/' near-end
	mut $H 's/return second \/ (least/return 1U || second \/ (least/' vote
	mut $H 's/err\[i\] < err\[b\]/err[i] > err[b]/' measure
	mut $H 's/if (f->run \&\& f->cut \&\& luma < 230U)/if (f->run \&\& luma < 230U)/' narrow-both
	mut $H 's/f->cut = aim < ev;/f->cut = 0;/' narrow-never
	mut $H 's/t40_aef_measure(f->err, 1U, 60U)/t40_aef_measure(f->err, 2U, 60U)/' narrow-index
	mut $H 's/aim \/ 2U : aim \/ 8U;/aim \/ 2U : 0U;/' highlight-near
	mut $H 's/^\tlo = hi = f->ev\[first\];/\tif (f->delay > first \&\& f->delay <= last + 1U)\n\t\tfirst = last = f->delay - 1U;\n&/' use-delay
	mut $R 's/^static unsigned int t40_ae_speed_tone T40AES;/static unsigned int t40_ae_speed_tone T40AES = 3;/' tone-default
	mut $R 's/if (t40_ae_fast_st.run) {/if (1) {/' tone-always
	mut $R '/WRITE_ONCE(t40_lce_tone_jump, true);/d' tone-jump
	mut $H 's/f->pin = ev;.*/;/' pin
	mut $H 's/f->used -= f->used < .*/;/' refund
	mut $H 's/if (f->pin != ev)/if (0)/' pin-clear
	mut $H 's/aim += luma > 3U.*/;/' highlight
	mut $H 's/f->conf < 2U/f->conf < 0U/' always
	mut $H 's/f->used += T40_AEF_COST;/;/' budget
	mut $H 's/if (r < ev \/ 2U)/if (0)/' floor
	mut $H 's/r > (uint64_t)ev + ev \/ 2U/0/' cap
	mut $H 's/st->refresh == 1U || //' refresh
	mut $H 's/st->stable = 1;/st->stable = 0;/' hold
	mut $H 's/st->tgt = tgt;/st->tgt = 0;/' target
	mut $R 's/static int t40_ae_speed_mode T40AES;/static int t40_ae_speed_mode T40AES = 4;/' default
	mut $R 's/t40_ae_speed_run == TX_ISP_AE_SPEED_LATCOMP ?$/t40_ae_speed_run ?/' select
	mut $R '/^\t\tmode = 0;.*the stock words/d' words
	mut $R '/t40_ae_fast_st.n = 0;/d' history
	mut $R '/t40_ae_fast_st.delay = 0;/d' forget-delay
	wait
	cat "$o"/*
	[ -n "$(cat "$o"/*)" ] && bad=1
	rm -rf "$o"
	[ $bad -eq 0 ] && echo "check_t40_ae_fast_1158: $n mutations caught"
	exit $bad
fi
d=$(cd "$d" && pwd)
fail=0
no() {
	echo "check_t40_ae_fast_1158: $1"
	fail=1
}
c=$d/t40/tx_isp_t40_recovered.c
grep -q '^static int t40_ae_speed_mode T40AES;$' "$c" || no "ae_speed default is not 0"
grep -A2 'ev1 = judge == T40_AEK_RESTART ? ev0 :' "$c" | tr -d '\n' | grep -q 't40_ae_speed_run == TX_ISP_AE_SPEED_LATCOMP ? *t40_ae_speed_step(&f3a_bank, f3a_evl, f3a_tgl, &t40_ae_tune_st, ev0, t40_ae_oem_diag\[1\], f3a_band) :$' || no "step selection"
grep -A2 't40_ae_speed_run == TX_ISP_AE_SPEED_LATCOMP ?' "$c" | grep -q '^ *t40_aet_tune2(&f3a_bank, f3a_evl, f3a_tgl, &t40_ae_tune_st, ev0, t40_ae_oem_diag\[1\], f3a_band);$' || no "stock step"
grep -A1 'if (mode == TX_ISP_AE_SPEED_LATCOMP)' "$c" | grep -q 'mode = 0;' || no "the fast law does not run on the stock words"
sw=$(grep -A3 'if (mode != t40_ae_speed_run) {' "$c")
echo "$sw" | grep -q 't40_ae_fast_st.n = 0;' || no "a switch keeps the old exposure history"
echo "$sw" | grep -q 't40_ae_fast_st.delay = 0;' || no "a switch keeps the measured loop delay"
grep -q 'ev = t40_ae_fast_step(&t40_ae_fast_st, b, evl, tgl, st, ev, luma, band, b->mp48\[10\]);' "$c" || no "loop delay is not the bank depth"
grep -q '^static unsigned int t40_ae_speed_tone T40AES;$' "$c" || no "ae_speed_tone default is not 0"
tn=$(grep -A10 'if (t40_ae_fast_st.run) {' "$c")
for x in 'if (tone & 1U)' 'WRITE_ONCE(t40_adr_tone_left, T40_AEK_TONE);' 'if (tone & 2U) {' 'WRITE_ONCE(t40_lce_tone_jump, true);' 'WRITE_ONCE(t40_lce_tone_left, T40_AEK_TONE);'; do
	echo "$tn" | grep -qF "$x" || no "tone curves: $x"
done
w=$(mktemp -d)
if ${CC:-cc} -O1 -Wall -Werror -DAE_TARGET_H="\"$d/t40/tx_isp_t40_ae_target.h\"" -DAE_FAST_H="\"$d/t40/tx_isp_t40_ae_fast.h\"" -o "$w/t" "$here/t40_ae_fast_host.c" -lm; then
	"$w/t" || fail=1
else
	no "host test does not build"
fi
# the loop delay is not what the bank says, limits, night, mixed light, noise
if ${CC:-cc} -O2 -Wall -Werror -DAE_TARGET_H="\"$d/t40/tx_isp_t40_ae_target.h\"" -DAE_API_H="\"$d/t40/tx_isp_t40_ae_api.h\"" -DAE_FAST_H="\"$d/t40/tx_isp_t40_ae_fast.h\"" -o "$w/d" "$here/t40_ae_delay_host.c" -lm; then
	"$w/d" || fail=1
else
	no "delay test does not build"
fi
rm -rf "$w"
[ $fail -eq 0 ] && echo "check_t40_ae_fast_1158: PASS"
exit $fail
