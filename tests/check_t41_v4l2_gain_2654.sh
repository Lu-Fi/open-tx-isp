#!/bin/sh
# check_t41_v4l2_gain_2654.sh [driver] [--mutate]   (openimp #2654, #2151 A3-13)
# T41 V4L2 sensor bridge (7.x): the gain the AE is told must be the gain the sensor makes. Before #2654 every sensor
# got the GC8613 table: sc5336 at AE step 25 made 1.78x, the AE counted 57x. Runs tx_isp_t41_v4l2_gain.h on the host
# against models of the sensor drivers, and checks that the bridge uses it.
d=${1:-$(dirname "$0")/../driver}; t=$(cd "$(dirname "$0")" && pwd); n=check_t41_v4l2_gain_2654
if [ "$2" = --mutate ]; then
	sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	for mut in 'gain.h:s/{ "sc5336", t41_gain_sc5336, ARRAY_SIZE(t41_gain_sc5336), 327680 }/{ "sc5336", t41_gain_gc8613, ARRAY_SIZE(t41_gain_gc8613), 393216 }/' \
		   'gain.h:s/if (min == T41_GAIN_UNITY_Q10 \&\&/if (0 \&\&/' \
		   'gain.h:s/log2_q16\[mid\] <= isp_gain/log2_q16[mid] < isp_gain/' \
		   'gain.h:s/cur + (cur >> 6)/cur + (cur >> 4)/' \
		   'gain.h:s/m = (m \* m) >> 30;/m = (m * m) >> 31;/' \
		   'gain.h:s/^	return -ENOENT;/	return 0;/' \
		   'gain.h:s/n <= max; n++/n < max; n++/' \
		   'sensor.c:s/s->gain_steps.val\[again\]/again/' \
		   'sensor.c:s/attr->max_again = s->gain_steps.max_log2;/attr->max_again = 393216;/' \
		   'sensor.c:s/	ret = v4l2_ctrl_s_ctrl(s->gain,/	if (again) ret = v4l2_ctrl_s_ctrl(s->gain,/' \
		   'sensor.c:s/^	t41_v4l2_gain_init(s);//'; do
		m=$(mktemp -d); mkdir "$m/t41"; cp "$d"/t41/tx_isp_t41_v4l2_gain.h "$d"/t41/tx_isp_t41_v4l2_sensor.c "$m/t41/"
		sed -i "${mut#*:}" "$m/t41/tx_isp_t41_v4l2_${mut%%:*}"; c=$((c + 1))
		if cmp -s "$m/t41/tx_isp_t41_v4l2_${mut%%:*}" "$d/t41/tx_isp_t41_v4l2_${mut%%:*}"; then echo "$n: mutant does not apply: $mut"; rc=1
		elif sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $mut"; rc=1; fi
		rm -rf "$m"
	done
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
f="$d/t41/tx_isp_t41_v4l2_sensor.c"
[ -f "$d/t41/tx_isp_t41_v4l2_gain.h" ] || fail "no gain steps per sensor (tx_isp_t41_v4l2_gain.h)"
o=$(mktemp); trap 'rm -f "$o"' EXIT
${HOSTCC:-cc} -Wall -Wextra -Werror -O1 -I"$d/t41" -o "$o" "$t/t41_v4l2_gain_2654.c" -lm || fail "host build"
"$o" || fail "gain steps"
grep -q 't41_gain_lut' "$f" && fail "one gain table for every sensor"
grep -q '^	attr->max_again = s->gain_steps.max_log2;' "$f" || fail "max_again not from the sensor"
grep -q '^	ret = v4l2_ctrl_s_ctrl(s->gain, s->gain_steps.val\[again\]);' "$f" || fail "set_expo: code not turned into the control value, or code 0 skipped (#2151)"
awk '/^	t41_v4l2_gain_init\(s\);/{g=NR} /^	t41_v4l2_fill_attr\(s\);/{a=NR} /^	t41_v4l2_active_sensor = s;/{s=NR} END{exit !(g&&g<a&&a<s)}' "$f" ||
	fail "gain steps must be there before the attributes and the active sensor"
echo "$n: OK"
