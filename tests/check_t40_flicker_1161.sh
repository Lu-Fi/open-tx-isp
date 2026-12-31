#!/bin/sh
# check_t40_flicker_1161.sh [repo] [--mutate]   (openimp #1161, oimp_flicker_plus on the T40)
# Band detector on synthetic rows (t40_band_host.c), the wiring (both switches default 0, nothing runs then), and with
# T40_OEM_KO (stock tx-isp-t40.ko) and python3 unicorn the detector byte for byte against the stock function.
here=$(cd "$(dirname "$0")" && pwd)
R=$here/..
[ -n "$1" ] && [ "$1" != --mutate ] && R=$1
H=driver/t40/tx_isp_t40_band.h
C=driver/t40/tx_isp_t40_recovered.c
if [ "$1" = --mutate ] || [ "$2" = --mutate ]; then
	o=$(mktemp -d)
	n=0
	mut() {
		n=$((n + 1))
		(
			t=$(mktemp -d)
			mkdir -p "$t/driver/t40"
			cp "$R/$H" "$R/$C" "$t/driver/t40/"
			sed -i "$2" "$t/$1"
			cmp -s "$R/$1" "$t/$1" && echo "mutation $3 stale"
			sh "$0" "$t" >/dev/null 2>&1
			[ $? -eq 1 ] || echo "mutation $3 not caught"
			rm -rf "$t"
		) >"$o/$n" &
		[ $((n % 8)) -eq 0 ] && wait
		return 0
	}
	mut $H 's/amp \/ 2U > var \/ 10U \* 7U/1/' explained
	mut $H 's/zone_lines \* (f ? 120U : 100U)/zone_lines * (f ? 100U : 120U)/' mains
	mut $H 's/if ((mode \& 2U) \&\& mains/if (mains/' mode2
	mut $H 's/if ((mode \& 1U) \&\& !b->open/if (!b->open/' mode1
	mut $H 's/b->hits\[0\] + b->hits\[1\] >= 4U))/0))/' close
	mut $H 's/<< b->back;/;/' backoff
	mut $H 's/if (renew \&\& steady \&\& !is_short)/if (steady)/' reference
	mut $C 's/^static int t40_flk_auto T40FLK;/static int t40_flk_auto T40FLK = 2;/' default
	mut $C 's/if (READ_ONCE(t40_flk_detect) || READ_ONCE(t40_flk_auto))/if (1)/' unconditional
	mut $C 's/if (READ_ONCE(t40_flk_auto))$/if (1)/' step-unconditional
	wait
	bad=$(cat "$o"/*)
	rm -rf "$o"
	[ -n "$bad" ] && echo "$bad" && exit 1
	echo "check_t40_flicker_1161: $n mutations caught"
	exit 0
fi
R=$(cd "$R" && pwd)
fail=0
has() {
	grep -q "$1" "$R/$C" || {
		echo "check_t40_flicker_1161: $2"
		fail=1
	}
}
has '^static int t40_flk_detect T40FLK;$' "ae_flicker_detect is not 0 by default"
has '^static int t40_flk_auto T40FLK;$' "antiflicker_auto is not 0 by default"
grep -A1 'if (READ_ONCE(t40_flk_detect) || READ_ONCE(t40_flk_auto))' "$R/$C" | grep -q '^ *t40_flk_frame(' || {
	echo "check_t40_flicker_1161: the detector is not behind its switches"
	fail=1
}
grep -A1 '^        if (READ_ONCE(t40_flk_auto))$' "$R/$C" | grep -q '^ *af_step = t40_flk_af_step(' || {
	echo "check_t40_flicker_1161: the grid is not behind antiflicker_auto"
	fail=1
}
w=$(mktemp -d)
if ${CC:-cc} -O2 -Wall -Wextra -Werror -DBAND_H="\"$R/$H\"" -o "$w/b" "$here/t40_band_host.c" -lm; then
	"$w/b" || fail=1
else
	fail=1
fi
if [ -r "${T40_OEM_KO:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	${CC:-cc} -O1 -DFLICKER_H="\"$here/../driver/common/tx_isp_flicker.h\"" -o "$w/h" "$here/t40_flicker/harness.c" &&
		python3 "$here/../tools/ko_emu/diff_t40_flicker.py" "$T40_OEM_KO" "$w/h" || fail=1
else
	echo "check_t40_flicker_1161: SKIP stock module comparison (T40_OEM_KO)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || fail=1
fi
rm -rf "$w"
[ $fail -eq 0 ] && echo "check_t40_flicker_1161: PASS"
exit $fail
