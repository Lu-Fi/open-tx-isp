#!/bin/sh
# check_t41_v4l2_lock_1604.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1604, same class as T20 #1597)
# T41 V4L2 sensor bridge (7.x only, CONFIG_TX_ISP_T41_V4L2): AddSensor reaches tx_isp_t41_v4l2_sensor_get() from
# tx_isp_unlocked_ioctl -> tx_isp_sensor_register_sensor -> t41_register_sensor without a lock, so two callers could
# both see no active sensor and attach it twice.  Guard: one static mutex; sensor_get runs its whole body
# (t41_v4l2_sensor_get_locked, active test included) under it; sensor_put clears the active pointer under it and only
# when it is the sensor being put.
# --mutate: every guard must fail on a mutant of the fixed source.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
V=$d/tx_isp_t41_v4l2_sensor.c
[ -f "$V" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fn() { awk -v h="$2" 'index($0, h) == 1 {p = 1} p {print} p && /^}/ {exit}' "$1"; }
chk() {
	f=0
	grep -q '^static DEFINE_MUTEX(t41_v4l2_sensor_lock);' "$1" || { echo "FAIL: no static bridge mutex"; f=1; }
	g=$(fn "$1" 'void *tx_isp_t41_v4l2_sensor_get(')
	echo "$g" | awk '/mutex_lock\(&t41_v4l2_sensor_lock\)/{l=NR} /t41_v4l2_sensor_get_locked\(/{c=NR} /mutex_unlock\(&t41_v4l2_sensor_lock\)/{u=NR} /return /{r++; last=NR}
		END{exit !(l && c && u && l < c && c < u && r == 1 && u < last)}' ||
		{ echo "FAIL: sensor_get does not run the lookup under the lock"; f=1; }
	b=$(fn "$1" 'static void *t41_v4l2_sensor_get_locked(')
	echo "$b" | grep -q 'if (t41_v4l2_active_sensor)' || { echo "FAIL: active test not in the locked body"; f=1; }
	echo "$b" | grep -q 'mutex_' && { echo "FAIL: locked body takes the mutex itself"; f=1; }
	p=$(fn "$1" 'void tx_isp_t41_v4l2_sensor_put(')
	echo "$p" | awk '/mutex_lock\(&t41_v4l2_sensor_lock\)/{l=NR} /if \(t41_v4l2_active_sensor == s\)/{q=NR} /t41_v4l2_active_sensor = NULL/{c=NR} /mutex_unlock\(&t41_v4l2_sensor_lock\)/{u=NR}
		END{exit !(l && q && c && u && l < q && q < c && c < u)}' ||
		{ echo "FAIL: sensor_put clears the active sensor outside the lock or unconditionally"; f=1; }
	[ "$(grep -c 't41_v4l2_active_sensor = ' "$1")" = 2 ] || { echo "FAIL: active sensor written outside get/put"; f=1; }
	return $f
}
chk "$V" || exit 1
if [ $mut = 1 ]; then
	t=$(mktemp); n=0
	for s in 's/^static DEFINE_MUTEX(t41_v4l2_sensor_lock);/static struct mutex t41_v4l2_sensor_lock;/' \
		'/^void \*tx_isp_t41_v4l2_sensor_get(/,/^}/{/mutex_lock(&t41_v4l2_sensor_lock);/d}' \
		'/^void \*tx_isp_t41_v4l2_sensor_get(/,/^}/{/mutex_unlock(&t41_v4l2_sensor_lock);/d}' \
		's/	if (t41_v4l2_active_sensor == s)/	if (1)/' \
		'/^void tx_isp_t41_v4l2_sensor_put(/,/^}/{/mutex_lock(&t41_v4l2_sensor_lock);/d}' \
		's/^static void \*t41_v4l2_sensor_get_locked(/void *t41_v4l2_sensor_get_unlocked(/'; do
		n=$((n + 1)); sed "$s" "$V" > "$t"
		cmp -s "$V" "$t" && { echo "mutant $n did not apply: $s"; rm -f "$t"; exit 1; }
		chk "$t" > /dev/null && { echo "mutant $n survived: $s"; rm -f "$t"; exit 1; }
	done
	rm -f "$t"; echo "mutants: $n/$n killed"
fi
echo "check_t41_v4l2_lock_1604: ok"
