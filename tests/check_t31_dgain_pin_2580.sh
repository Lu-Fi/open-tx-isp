#!/bin/sh
# check_t31_dgain_pin_2580.sh [driver/t31] [--mutate]   (openimp #2580)
# A gain pinned by SetAeAttr before the first frame (tisp_ae_ctrls[1..4] still 0) must reach frame 1 and stay; a freeze set
# before it keeps that frame's gains; full manual applies the words as stock does (tx-isp-t31.ko 0x5196c).
# Host test: tisp_set_ae0_ag() and tisp_ae_gain_hold_active() run with a sensor that takes any analog and no digital gain.
d=${1:-$(dirname "$0")/../driver/t31}
t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31] [--mutate]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ "$2" = --mutate ]; then
	n=0
	for m in 's/^    } else if (tisp_ae_gain_hold_active()) {.*/    } else if (tisp_ae_gain_hold_active() \&\& tisp_ae_ctrls[1] != 0) {/' \
		's/ag = tisp_ae_ctrls\[1\] ? tisp_ae_ctrls\[1\] : ag;/ag = tisp_ae_ctrls[1];/' \
		's/tisp_ae_ctrls\[2\] ? tisp_ae_ctrls\[2\] : one_q/tisp_ae_ctrls[2]/' \
		's/tisp_ae_ctrls\[4\] ? tisp_ae_ctrls\[4\] : dg)/tisp_ae_ctrls[4])/' \
		's/^    if (tisp_ae_ctrls\[0\] != 0) {$/    if (0) {/' \
		's/tisp_ae_ctrls\[36\] != 0 ||$/0 ||/'; do
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "check_t31_dgain_pin_2580: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "check_t31_dgain_pin_2580: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; n=$((n + 1))
	done
	echo "check_t31_dgain_pin_2580: $n mutants caught"; exit 0
fi
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
for f in 'static bool tisp_ae_gain_hold_active(void)' 'static void tisp_set_ae0_ag(uint32_t ag, uint32_t dg)'; do
	awk -v f="$f" '$0 == f {on = 1} on {print} on && /^}/ {exit}' "$t" > "$w/one"
	[ -s "$w/one" ] || { echo "check_t31_dgain_pin_2580: not found: $f"; exit 1; }
	cat "$w/one" >> "$w/fn.c"
done
cat > "$w/t.c" <<'EOF'
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define pr_info(...) do { } while (0)
static uint32_t tisp_ae_ctrls[38], ag_new, dg_new, ae0_req_ag, ae0_req_dg, IspAeFlag;
static int ae_freeze, ae_freeze_gain, isp_ae_log;
static struct { uint32_t data[32]; } _AePointPos = { { 10 } }, _ae_reg;
static uint32_t fix_point_mult2_32(uint32_t q, uint32_t a, uint32_t b) { return (uint32_t)(((uint64_t)a * b) >> q); }
static uint32_t fix_point_div_32(uint32_t q, uint32_t n, uint32_t d) { return (uint32_t)(((uint64_t)n << q) / d); }
static uint32_t tisp_set_sensor_analog_gain(uint32_t g) { return g; }
static uint32_t tisp_set_sensor_digital_gain_short(uint32_t g) { (void)g; return 0x400; }
#include "fn.c"
static int bad;
/* flag / word / value of one SetAeAttr, frame 1 gives (a1, d1), frame 2 (a2, d2); wanted applied tuple */
static void run(const char *name, int flag, int word, uint32_t v, int freeze, uint32_t a1, uint32_t d1, uint32_t wa, uint32_t wd)
{
	int f;

	memset(tisp_ae_ctrls, 0, sizeof(tisp_ae_ctrls));
	tisp_ae_ctrls[8] = 0x4000;	/* max. ISP digital gain 16x */
	ae_freeze = freeze;
	if (flag >= 0) {
		tisp_ae_ctrls[flag] = 1;
		tisp_ae_ctrls[word] = v;
	}
	for (f = 1; f <= 3; f++) {
		tisp_set_ae0_ag(f == 1 ? a1 : 0x2345, f == 1 ? d1 : 0x567);
		if (_ae_reg.data[1] != wa || _ae_reg.data[2] != wd || tisp_ae_ctrls[1] != wa || tisp_ae_ctrls[4] != wd) {
			printf("%s: frame %d analog 0x%x ISP digital 0x%x, want 0x%x 0x%x\n", name, f, _ae_reg.data[1],
			       _ae_reg.data[2], wa, wd);
			bad = 1;
		}
	}
}
int main(void)
{
	run("ISP digital gain 2x", 15, 4, 0x800, 0, 0x600, 0x400, 0x600, 0x800);
	run("sensor digital gain 2x", 36, 2, 0x800, 0, 0x600, 0x400, 0x600, 0x800);
	run("analog gain 3x", 14, 1, 0xc00, 0, 0x600, 0x400, 0xc00, 0x400);
	run("freeze", -1, 0, 0, 1, 0x600, 0x500, 0x600, 0x500);
	run("full manual", 0, 1, 0xc00, 0, 0x600, 0x500, 0xc00, 0x400);
	return bad;
}
EOF
$CC -Wall -Wno-unused -O1 -o "$w/t" "$w/t.c" || { echo "check_t31_dgain_pin_2580: compile failed"; exit 1; }
"$w/t" || { echo "check_t31_dgain_pin_2580: FAIL"; exit 1; }
echo "check_t31_dgain_pin_2580: ok"
