#!/bin/sh
# check_t40_sensor_reinit_1818.sh [--mutate] [file]   (Lu-Fi/openimp #1818)
# Since #1756 RELEASE_SENSOR (DelSensor) drops the sensor i2c client per session; the re-probed sensor
# must get its core init again (vendor tx_isp_vin_init 0x6700 calls it at 0x6784 on every call), else the
# MIPI VIC start skips it, sensor_s_stream writes nothing and the next session has no frames / ISP IRQs.
# Checks: the once flag regtrace_sensor_core_initialized is cleared on client drop, on sensor subdev
# release and at session end; RELEASE_SENSOR stops a parked pipeline before it drops the client.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t40/tx_isp_t40_recovered.c}
body() { awk -v h="$2" '$0 == h {p = 1} p {print} p && /^}/ {exit}' "$1"; }
check() { # $1 = file
	bad=0
	for h in 'static void regtrace_t40_drop_sensor_client(const char *why)' \
		'static int regtrace_release_sensor_subdev(uintptr_t sd)' \
		'static void regtrace_t40_pipe_session_end(void)'; do
		b=$(body "$1" "$h"); [ -n "$b" ] || { echo "missing: $h"; bad=1; continue; }
		printf '%s\n' "$b" | grep -q 'regtrace_sensor_core_initialized = 0;' ||
			{ echo "no core-init reset in: $h"; bad=1; }
	done
	b=$(body "$1" 'static long regtrace_tx_isp_sensor_release_ioctl(unsigned long arg)')
	e=$(printf '%s\n' "$b" | grep -n 'regtrace_t40_pipe_session_end();' | head -1 | cut -d: -f1)
	d=$(printf '%s\n' "$b" | grep -n 'regtrace_t40_drop_sensor_client("release sensor");' | head -1 | cut -d: -f1)
	[ -n "$e" ] && [ -n "$d" ] && [ "$e" -lt "$d" ] ||
		{ echo "RELEASE_SENSOR does not stop the parked pipeline before the client drop"; bad=1; }
	n=$(grep -c 'regtrace_sensor_core_initialized = 1;' "$1")
	[ "$n" = 1 ] || { echo "core-init flag set $n times (want 1)"; bad=1; }
	return $bad
}
check "$f" || { echo "check_t40_sensor_reinit_1818: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	t=$(mktemp -d); trap 'rm -rf "$t"' EXIT; k=0; dead=0
	for m in '0,/regtrace_sensor_core_initialized = 0;/s//(void)0;/' \
		'/next session runs the sensor core init/s/regtrace_sensor_core_initialized = 0;/(void)0;/' \
		'/a new sensor subdev gets its core init/s/regtrace_sensor_core_initialized = 0;/(void)0;/' \
		'/the re-probed sensor needs its core init/s/regtrace_sensor_core_initialized = 0;/(void)0;/' \
		'/^    regtrace_t40_pipe_session_end();$/d'; do
		k=$((k + 1)); sed "$m" "$f" > $t/m.c
		cmp -s "$f" $t/m.c && { echo "mutant $k did not apply"; continue; }
		check $t/m.c >/dev/null && echo "mutant $k survived" || dead=$((dead + 1))
	done
	[ $dead = $k ] || { echo "check_t40_sensor_reinit_1818: FAIL ($dead/$k mutants died)"; exit 1; }
	echo "check_t40_sensor_reinit_1818: mutants $dead/$k died"
fi
echo "check_t40_sensor_reinit_1818: PASS"
