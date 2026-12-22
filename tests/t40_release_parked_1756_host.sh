#!/bin/sh
# t40_release_parked_1756_host.sh [--mutate]   (Lu-Fi/openimp #1756)
# RELEASE_SENSOR (DelSensor) must not count the parked-pipeline phantom VIC reference (#1207) as an active
# stream: after the last channel stopped, IMP_ISP_DelSensor/IMP_ISP_Close failed (-EINVAL) on T40.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t40/tx_isp_t40_recovered.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t40_release_parked_1756_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fn=$(awk '/^static bool regtrace_t40_sensor_streaming\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$fn" ] || { echo "t40_release_parked_1756_host: FAIL (function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		printf '%s\n' '#include <stdbool.h>' '#include <stdio.h>' 'static int regtrace_vinum_vic_refcnt[2];' \
			'static bool regtrace_t40_pipe_parked[2];'
		printf '%s\n' "$fn" | sed "$1"
		cat <<'M'
int main(void) {
	int bad = 0;
	if (regtrace_t40_sensor_streaming()) { puts("idle streaming"); bad++; }
	regtrace_vinum_vic_refcnt[0] = 1; if (!regtrace_t40_sensor_streaming()) { puts("1 stream missed"); bad++; }
	regtrace_t40_pipe_parked[0] = true;
	if (regtrace_t40_sensor_streaming()) { puts("parked phantom counted"); bad++; }
	regtrace_vinum_vic_refcnt[0] = 2; if (!regtrace_t40_sensor_streaming()) { puts("parked + stream missed"); bad++; }
	regtrace_vinum_vic_refcnt[0] = 0; regtrace_t40_pipe_parked[0] = false; regtrace_vinum_vic_refcnt[1] = 1;
	if (!regtrace_t40_sensor_streaming()) { puts("vinum1 stream missed"); bad++; }
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t40_release_parked_1756_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	for m in 's/(regtrace_t40_pipe_parked\[vinum\] ? 1 : 0)/0/' 's/? 1 : 0)/? 0 : 0)/' 's/vinum < 2/vinum < 1/' \
		's/return true;/return false;/' 's/return false;$/return true;/' 's/refcnt\[vinum\] >/refcnt[vinum] >=/'; do
		run "$m" >/dev/null 2>&1 && { echo "mutant survived: $m"; exit 1; }
	done
fi
echo "t40_release_parked_1756_host: PASS"
