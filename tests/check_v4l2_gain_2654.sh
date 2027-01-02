#!/bin/sh
# check_v4l2_gain_2654.sh [driver] [--mutate]   (openimp #2654, #2656, #2151 A3-13)
# V4L2 sensor bridges of T31 and T41 (7.x): the gain the AE is told must be the gain the sensor makes. Before, one table
# served every sensor: on T41 the sc5336 made 1.78x at the step the AE counts as 57x (GC8613 table), on T31 the indices of
# the sc2336 table were clamped to 1x by the Q10 controls of the 7.4 sensor drivers. Runs driver/common/tx_isp_v4l2_gain.h
# on the host against models of the sensor drivers, and checks that both bridges use it.
d=${1:-$(dirname "$0")/../driver}; t=$(cd "$(dirname "$0")" && pwd); n=check_v4l2_gain_2654
G=common/tx_isp_v4l2_gain.h; T41=t41/tx_isp_t41_v4l2_sensor.c; T31=t31/tx_isp_v4l2_sensor.c; T20=t20/tx_isp_t20_bridge.c
if [ "$2" = --mutate ]; then
	sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	mutant() { # file, sed expression
		m=$(mktemp -d); mkdir "$m/t20" "$m/t31" "$m/t41" "$m/common"; c=$((c + 1))
		for x in $G $T41 $T31 $T20; do cp "$d/$x" "$m/$x"; done
		sed -i "$2" "$m/$1"
		if cmp -s "$m/$1" "$d/$1"; then echo "$n: mutant does not apply: $1 $2"; rc=1
		elif sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $1 $2"; rc=1; fi
		rm -rf "$m"
	}
	mutant $G 's/{ "sc5336", tx_v4l2_gain_sc, ARRAY_SIZE(tx_v4l2_gain_sc), 327680 }/{ "sc5336", tx_v4l2_gain_gc8613, ARRAY_SIZE(tx_v4l2_gain_gc8613), 393216 }/'
	mutant $G '/{ "sc2336", tx_v4l2_gain_sc,/d'
	mutant $G '/{ "jxf23", tx_v4l2_gain_jxf23,/d'
	mutant $G 's/76672, 81784,/76672, 80000,/'
	mutant $T20 '/^	ret = tx_isp_t20_v4l2_index_gains(/s/=.*/= 0;/'
	mutant $T20 's/c->gain_raw\[i\] = g->val\[i\]/c->gain_raw[i] = g->log2_q16[i]/'
	mutant $T20 's/c->n_gains = g->num/c->n_gains = 1/'
	mutant $G 's/if (min == TX_V4L2_GAIN_UNITY_Q10 \&\&/if (0 \&\&/'
	mutant $G 's/log2_q16\[mid\] <= isp_gain/log2_q16[mid] < isp_gain/'
	mutant $G 's/cur + (cur >> 6)/cur + (cur >> 4)/'
	mutant $G 's/m = (m \* m) >> 30;/m = (m * m) >> 31;/'
	mutant $G 's/^	return -ENOENT;/	return 0;/'
	mutant $G 's/n <= max; n++/n < max; n++/'
	for f in $T41 $T31; do
		mutant $f 's/s->gain_steps.val\[again\]/again/'
		mutant $f 's/attr->max_again = s->gain_steps.max_log2;/attr->max_again = 393216;/'
		mutant $f 's/	ret = v4l2_ctrl_s_ctrl(s->gain,/	if (again) ret = v4l2_ctrl_s_ctrl(s->gain,/'
		mutant $f 's/^	t[x4][1_]*v4l2_gain_init(s);//'
		mutant $f 's/^	return tx_v4l2_gain_steps_alloc(.*/	return 0;/'
	done
	mutant $T31 's/^	fps = s->sensor.video.fps;/	fps = (30 << 16) | 1;/'
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
[ -f "$d/$G" ] || fail "no gain steps per sensor ($G)"
o=$(mktemp); trap 'rm -f "$o"' EXIT
${HOSTCC:-cc} -Wall -Wextra -Werror -O1 -I"$d/common" -o "$o" "$t/v4l2_gain_2654.c" -lm || fail "host build"
"$o" || fail "gain steps"
for x in $T41:t41_v4l2 $T31:tx_v4l2; do
	f="$d/${x%%:*}"; p=${x#*:}; b=${x%%/*}
	[ -f "$f" ] || fail "$b: no bridge"
	grep -q 'gain_lut' "$f" && fail "$b: one gain table for every sensor"
	grep -q '^	return tx_v4l2_gain_steps_alloc(&s->gain_steps, isp_gain, sensor_again);' "$f" || fail "$b: alloc_again not from the steps of the sensor"
	grep -q '^	attr->max_again = s->gain_steps.max_log2;' "$f" || fail "$b: max_again not from the sensor"
	grep -q '^	ret = v4l2_ctrl_s_ctrl(s->gain, s->gain_steps.val\[again\]);' "$f" || fail "$b: set_expo: code not turned into the control value, or code 0 skipped (#2151)"
	awk -v p="$p" '$0 == "\t" p "_gain_init(s);"{g=NR} /^	t41_v4l2_fill_attr\(s\);/{a=NR} p=="tx_v4l2"&&/^	attr->max_again = /{a=NR}
		/^	t41_v4l2_active_sensor = s;/||/^	tx_isp_v4l2_sensor_sd = &sensor->sd;/{s=NR} END{exit !(g&&g<a&&a<s)}' "$f" ||
		fail "$b: gain steps must be there before the attributes and the active sensor"
done
# T31: a stream restart reads the timing again; the rate set by SetSensorFPS must not fall back to a constant
awk '/^static int tx_v4l2_sensor_update\(/{on=1} on{print} on&&/^}/{exit}' "$d/$T31" | grep -q '^	fps = s->sensor.video.fps;' ||
	fail "t31: the frame rate is reset by a stream restart"
# T10 / T20 (T10 builds the same file): the steps of an index control replace those of the shim before the attributes are made
f="$d/$T20"; [ -f "$f" ] || fail "t20: no bridge"
awk '/^	ret = shim_core_bind\(/{b=NR} /^	ret = tx_isp_t20_v4l2_index_gains\(&b->core\);/{g=NR} /^	ret = tx_isp_t20_v4l2_fill_attr\(b\);/{a=NR} END{exit !(b&&g&&a&&b<g&&g<a)}' "$f" || fail "t20: index gains not set between bind and attributes"
for l in 'if (c->gain->minimum)' 'c->gain_raw[i] = g->val[i];' 'c->gain_log2[i] = g->log2_q16[i];' 'c->n_gains = g->num;'; do grep -qF "$l" "$f" || fail "t20: missing: $l"; done
echo "$n: OK"
