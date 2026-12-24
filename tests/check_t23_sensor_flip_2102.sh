#!/bin/sh
# check_t23_sensor_flip_2102.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2102)
# Split flip (sensor shvflip=1): the SDK set_vflip template of sc3336 / sc2331 / gc2083 / sc231hai / sc200ai returns
# -1 when its I2C read and write succeeded ("int ret = -1; ret += sensor_read(); ret += sensor_write();"); an I2C
# error makes it < -1.  The open driver took the -1 as "sensor flip failed" and flipped V in the MSCA as well
# (double flip: picture not flipped), and the resync after every stream-on fell back the same way.  Stock sends the
# event and ignores the result.  Host model: the real bodies of regtrace_t23_sensor_flip_set, regtrace_t23_flip_route
# and regtrace_t23_sensor_flip_resync against a sensor stub with a chosen result.
# --mutate: every source mutant must make the model fail.
N=check_t23_sensor_flip_2102
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; F=$D/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

model() {	# model <core.c>
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
typedef uint32_t u32;
#define KERN_WARNING ""
#define printk(...) ((void)0)
#define REGTRACE_TX_ISP_EVENT_SENSOR_VFLIP 0x02000010U
enum { T23C_SENSOR_FLIP, T23C_SENSOR_FLIP_DONE };
static void t23_crumb(u32 s, u32 a) { (void)s; (void)a; }
static int regtrace_t23_sensor_flip_mode = -1;
static bool regtrace_t23_core_started;
static unsigned int sensor_mount_flip;
static uint32_t regtrace_t23_hvflip_request;
static bool regtrace_t23_hvflip_sensor_v;
static int sens_ret, sens_calls; static uint32_t sens_val;
static int msca_calls; static uint32_t msca;
static int regtrace_t23_call_sensor_ioctl(uint32_t ev, uint32_t *v) { (void)ev; sens_calls++; sens_val = *v; return sens_ret; }
static int regtrace_t23_lsc_follow_sensor_flip(void) { return 0; }
static void regtrace_t23_isp_flip_apply(uint32_t m) { msca_calls++; msca = m; }
EOF
	for re in '^static int regtrace_t23_sensor_flip_set[(]uint32_t mode[)]$' \
		'^static void regtrace_t23_flip_route[(]uint32_t mode, bool split[)]$' \
		'^static void regtrace_t23_sensor_flip_resync[(]void[)]$'; do
		b=$(awk -v re="$re" '$0 ~ re {p=1} p {print} p && /^}/ {exit}' "$1")
		[ -n "$b" ] || { echo "function not found: $re" >&2; return 3; }
		printf '%s\n' "$b"
	done
	cat <<'EOF'
static int bad;
static void eq(const char *w, long got, long want) { if (got != want) { if (!bad) printf("%s = %ld, want %ld\n", w, got, want); bad = 1; } }
static void reset(int r) { sens_ret = r; sens_calls = msca_calls = 0; msca = 0xff; regtrace_t23_sensor_flip_mode = -1; regtrace_t23_hvflip_sensor_v = false; }
int main(void)
{
	int r;
	/* SDK template success (-1) and plain 0: V on the sensor only, MSCA without V */
	for (r = 0; r >= -1; r--) {
		reset(r); regtrace_t23_flip_route(3, true);
		eq("sensor value (HV split)", sens_val, 2); eq("sensor V held", regtrace_t23_hvflip_sensor_v, 1);
		eq("MSCA mode (no double V)", msca, 1); eq("flip mode cached", regtrace_t23_sensor_flip_mode, 2);
		/* stream-on resync: the sensor V is sent again and stays */
		sens_calls = msca_calls = 0; regtrace_t23_sensor_flip_resync();
		eq("resync sensor calls", sens_calls, 1); eq("resync MSCA fallback", msca_calls, 0);
		eq("resync keeps sensor V", regtrace_t23_hvflip_sensor_v, 1);
	}
	/* real I2C errors (-EIO, -1 + -EIO): both axes go to the MSCA */
	for (r = -5; r >= -6; r--) {
		reset(r); regtrace_t23_flip_route(3, true);
		eq("error: sensor V not held", regtrace_t23_hvflip_sensor_v, 0); eq("error: MSCA mode", msca, 3);
		eq("error: flip mode not cached", regtrace_t23_sensor_flip_mode, -1);
	}
	/* resync failure after a good flip: MSCA takes over */
	reset(-1); regtrace_t23_flip_route(2, true); sens_ret = -6; msca_calls = 0; regtrace_t23_sensor_flip_resync();
	eq("resync error: fallback", msca_calls, 1); eq("resync error: MSCA = request", msca, 2);
	eq("resync error: sensor V dropped", regtrace_t23_hvflip_sensor_v, 0);
	/* the explicit control path: flip_set reports success for the template value */
	reset(-1); eq("flip_set(-1 template) result", regtrace_t23_sensor_flip_set(2), 0);
	reset(-22); eq("flip_set(-EINVAL) result", regtrace_t23_sensor_flip_set(2), -22);
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (SDK -1 = flip done: no MSCA double flip, resync keeps the sensor V; I2C errors still fall back)"
[ $mut = 1 ] || exit 0
k=0; n=0
S='/^static int regtrace_t23_sensor_flip_set(uint32_t mode)$/,/^}/'
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$S$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
old_minus1_is_error|s/^    if (ret == -1)$/    if (0)/
any_negative_ok|s/^    if (ret == -1)$/    if (ret < 0)/
wrong_value|s/^    if (ret == -1)$/    if (ret == -5)/
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
