#!/bin/sh
# check_t31_wdr_switch_1783.sh [driver/t31] [--mutate]   (openimp #1783)
# TX_ISP_WDR_ENABLE / _DISABLE (0x800456d8 / 0x800456d9) must run the stock sequence of tx-isp-t31.ko (b5ba5fa8)
# tx_isp_unlocked_ioctl 0xf650 / 0xf6fc (were empty stubs): unchanged core+0x17c (wdr_mode) -> 0; else store it and,
# from the second change on (.bss wdr_switch 0x668), notify WDR_STOP (0x2000013), tisp_s_wdr_en(mode), notify
# SENSOR_WDR (0x200000c) and clear the sensor attribute words +172 +220 +156 +228 +160; return 0.
# Host test: tx_isp_wdr_switch() is compiled with stubs and its call trace is compared with the stock sequence.
# --mutate: five source mutants must fail.
d=${1:-$(dirname "$0")/../driver/t31}
t=$d/tx_isp_module.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31] [--mutate]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ "$2" = --mutate ]; then
	n=0
	for m in 's/^    t31_wdr_switch = 1;$//' \
		's/^        tisp_s_wdr_en(val);$/        tisp_s_wdr_en(1);/' \
		's/^            attr->again_short = 0;$//' \
		's/isp_dev->wdr_mode == 1 : isp_dev->wdr_mode == 0/isp_dev->wdr_mode : !isp_dev->wdr_mode/' \
		's/return tx_isp_wdr_switch(isp_dev, 0);/return 0;/'; do
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_module.c"
		cmp -s "$t" "$w/tx_isp_module.c" && { echo "check_t31_wdr_switch_1783: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "check_t31_wdr_switch_1783: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; n=$((n + 1))
	done
	echo "check_t31_wdr_switch_1783: $n mutants caught"; exit 0
fi
grep -q '^    case 0x800456d8: /\* TX_ISP_WDR_ENABLE: stock 0xf650 \*/$' "$t" &&
	grep -A1 '^    case 0x800456d8:' "$t" | grep -q '^        return tx_isp_wdr_switch(isp_dev, 1);$' &&
	grep -A1 '^    case 0x800456d9:' "$t" | grep -q '^        return tx_isp_wdr_switch(isp_dev, 0);$' ||
	{ echo "check_t31_wdr_switch_1783: ioctl cases 0x800456d8/0x800456d9 do not call tx_isp_wdr_switch(isp_dev, 1/0)"; exit 1; }
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
awk '/^static int t31_wdr_switch;$/{on=1} on{print} on&&/^}$/{exit}' "$t" > "$w/fn.c"
grep -q '^static int tx_isp_wdr_switch(struct tx_isp_dev \*isp_dev, int enable)$' "$w/fn.c" ||
	{ echo "check_t31_wdr_switch_1783: tx_isp_wdr_switch not found"; exit 1; }
cat > "$w/t.c" <<'EOF'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#define BUILD_BUG_ON(c) _Static_assert(!(c), #c)
#define TX_ISP_EVENT_SENSOR_WDR 0x200000c
#define TX_ISP_EVENT_SENSOR_WDR_STOP 0x2000013
struct tx_isp_sensor_attribute { unsigned char pad[156]; uint32_t again, dgain; unsigned char p2[8]; uint32_t integration_time;
	unsigned char p3[44]; uint32_t integration_time_short, max_again_short, again_short; };
struct tx_isp_video_in { struct tx_isp_sensor_attribute *attr; };
struct tx_isp_sensor { struct tx_isp_video_in video; };
struct tx_isp_dev { uint32_t wdr_mode; struct tx_isp_sensor *sensor; };
static char tr[512];
static void rec(const char *s) { strcat(tr, s); }
static int tx_isp_notify(void *m, unsigned int ev, void *data) { char b[40]; (void)m; sprintf(b, "N%x:%d ", ev, *(int *)data); rec(b); return -5; }
static int tisp_s_wdr_en(int en) { char b[16]; sprintf(b, "W%d ", en); rec(b); return -7; }
#include "fn.c"
static struct tx_isp_sensor_attribute a;
static void fill(void) { memset(&a, 0x5a, sizeof(a)); }
static int clr(void) { return !a.again && !a.dgain && !a.integration_time && !a.integration_time_short && !a.again_short && a.max_again_short == 0x5a5a5a5a; }
int main(void)
{
	struct tx_isp_sensor s = { { &a } };
	struct tx_isp_dev d = { 0, &s };
	int bad = 0, r;
	/* stock: first change only stores the mode */
	fill(); tr[0] = 0; r = tx_isp_wdr_switch(&d, 1);
	bad |= r || d.wdr_mode != 1 || tr[0] || clr();
	/* unchanged -> nothing */
	tr[0] = 0; r = tx_isp_wdr_switch(&d, 1); bad |= r || tr[0] || d.wdr_mode != 1;
	/* second change: full sequence */
	fill(); tr[0] = 0; r = tx_isp_wdr_switch(&d, 0);
	bad |= r || d.wdr_mode != 0 || strcmp(tr, "N2000013:0 W0 N200000c:0 ") || !clr();
	fill(); tr[0] = 0; r = tx_isp_wdr_switch(&d, 1);
	bad |= r || d.wdr_mode != 1 || strcmp(tr, "N2000013:1 W1 N200000c:1 ") || !clr();
	/* stock compares enable with == 1, disable with == 0: mode 2 (sysfs) is a change for both */
	d.wdr_mode = 2; tr[0] = 0; r = tx_isp_wdr_switch(&d, 1); bad |= r || d.wdr_mode != 1 || strcmp(tr, "N2000013:1 W1 N200000c:1 ");
	d.wdr_mode = 2; tr[0] = 0; r = tx_isp_wdr_switch(&d, 0); bad |= r || d.wdr_mode != 0 || strcmp(tr, "N2000013:0 W0 N200000c:0 ");
	/* no sensor attribute: sequence without the clears, no crash */
	s.video.attr = 0; tr[0] = 0; r = tx_isp_wdr_switch(&d, 1); bad |= r || strcmp(tr, "N2000013:1 W1 N200000c:1 ");
	printf("%s\n", bad ? "FAIL" : "OK");
	return bad;
}
EOF
$CC -std=gnu11 -Wall -Werror -Wno-unused-function -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "check_t31_wdr_switch_1783: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" | grep -qx OK || { echo "check_t31_wdr_switch_1783: call trace differs from stock 0xf650/0xf6fc"; exit 1; }
echo "check_t31_wdr_switch_1783: OK"
