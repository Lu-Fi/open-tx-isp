#!/bin/sh
# check_t33_ae_speed_1581.sh [driver] [--mutate]   (Lu-Fi/openimp#1581)
# T33 ae_speed 5 (fast fall): with T33_IQ_BIN (cv2005 PRJ008 bin) the closed-loop host test t33_ae_speed_1581_host.c
# on the real T33 AE flow with the driver hook header, and ae_speed 0 of that build bit-identical (per-frame
# allocation hash) to the build without the hook header; without the bin only the wiring greps run.
d=${1:-$(dirname "$0")/../driver}
here=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; cmp -s "$d/$1" "$t/driver/$1" && { echo "mutation $3 stale"; bad=1; }; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t32/tx_isp_t32_aespeed.h 's/static int t32_ae_speed_mode T32AES;/static int t32_ae_speed_mode T32AES = 5;/' default
	mut t32/tx_isp_t33_aealg.h '/T32_AE_SPEED_PREDICT(ch, a->b.T, a->b.B, &mean);	\/\* openimp #1581/d' hook
	mut t32/tx_isp_t33_aealg.h 's/W = T33_AE_FALL_FAR(ch, W, d1 - fl);/(void)0;/' far
	if [ -r "${T33_IQ_BIN:-}" ]; then
		mut t32/tx_isp_t32_aespeed.h 's/? (q4) << 1 : (q4))/? (q4) : (q4))/' floor
		mut t32/tx_isp_t32_aespeed.h 's/if (tgt \&\& m >= 2 \* tgt) {/if (tgt \&\& m >= tgt) {/' dipguard
		mut t32/tx_isp_t32_aespeed.h 's/^\t\t\*mean = m;\t\t\t\/\* near/\t\t(void)m;\t\t\t\/* near/' near
		mut t32/tx_isp_t32_aespeed.h 's/m = x_now < x_eff ? tx_isp_ae_speed_predict(\*mean, x_now, x_eff) : \*mean;/m = *mean;/' predict
		mut t32/tx_isp_t32_aespeed.h 's/(t33_ae_speed_ff\[(ch) \& 3\] ? (q4) << 1 : (q4))/((q4) << 1)/' offbitexact
	else
		echo "check_t33_ae_speed_1581: closed-loop mutants SKIP (no T33_IQ_BIN)"
	fi
	[ $bad -eq 0 ] && echo "check_t33_ae_speed_1581: mutations caught"
	exit $bad
fi
d=$(cd "$d" && pwd)
fail=0
no() { echo "check_t33_ae_speed_1581: $1"; fail=1; }
for f in t32/tx_isp_t32_aespeed.h t32/tx_isp_t33_aealg.h; do [ -f "$d/$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q 'static int t32_ae_speed_mode T32AES;' "$d/t32/tx_isp_t32_aespeed.h" || no "ae_speed default is not 0"
grep -q 'T32_AE_SPEED_PREDICT(ch, a->b.T, a->b.B, &mean);	/\* openimp #1581' "$d/t32/tx_isp_t33_aealg.h" || no "T33 predictor hook missing"
grep -q 'W = T33_AE_FALL_FAR(ch, W, d1 - fl);' "$d/t32/tx_isp_t33_aealg.h" || no "far-phase hook missing"
grep -q '^#define T33_AE_FALL_FLOOR(ch, q4) (q4)$' "$d/t32/tx_isp_t33_aealg.h" && grep -q '^#define T33_AE_FALL_FAR(ch, W, lo) (W)$' "$d/t32/tx_isp_t33_aealg.h" || no "the law's defaults are not the vendor floor / step"
if [ -r "${T33_IQ_BIN:-}" ]; then
	b=$(mktemp); s=$(mktemp -d); cp "$here/t33_ae_speed_1581_host.c" "$here/tx_isp_t33_ae_test.c" "$s/"; cp -r "$here/t33_aespeed_shim" "$s/"
	sed -i "s#\.\./driver/t32/#$d/t32/#g" "$s/tx_isp_t33_ae_test.c"
	if $CC -O2 -std=gnu99 -Wall -Wextra -Werror -DT33_WITH_HOOK -I"$s/t33_aespeed_shim" -I"$d/t32" "$s/t33_ae_speed_1581_host.c" -o "$b.h" -lm 2>/dev/null &&
	   $CC -O2 -std=gnu99 -Wall -Wextra -Werror -I"$s/t33_aespeed_shim" -I"$d/t32" "$s/t33_ae_speed_1581_host.c" -o "$b.p" -lm 2>/dev/null; then
		"$b.h" > "$b.ho" 2>&1 || no "closed loop (set 5 floor / dip / speed rows)"
		"$b.p" > "$b.po" 2>&1 || no "plain build"
		for l in 2 4; do
			a=$(sed -n "s/^lat $l trace 0 \([0-9a-f]*\).*/\1/p" "$b.ho"); p=$(sed -n "s/^lat $l trace 0 \([0-9a-f]*\).*/\1/p" "$b.po")
			[ -n "$a" ] && [ "$a" = "$p" ] || no "ae_speed 0 is not bit-identical to the law without the hook (lat $l: $a / $p)"
		done
		grep 'trace [05]' "$b.ho" | sed 's/deepest fall run/min/'
	else
		no "build"
	fi
	rm -rf "$s" "$b" "$b.h" "$b.p" "$b.ho" "$b.po"
else
	echo "check_t33_ae_speed_1581: closed loop SKIP (no T33_IQ_BIN)"
fi
[ $fail -eq 0 ] && echo "check_t33_ae_speed_1581: ok"
exit $fail
