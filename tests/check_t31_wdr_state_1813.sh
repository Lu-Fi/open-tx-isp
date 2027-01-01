#!/bin/sh
# check_t31_wdr_state_1813.sh [driver/t31] [--mutate]   (openimp #1813)
# 1. tisp_init sensor info word 0x17 is core+0x17c (wdr_mode, the WDR ioctl state): stock tx-isp-t31.ko (86b9235f)
#    ispcore_core_ops_init 0x69088 `lw v0,380(s0)`, 0x6908c `sw v0,116(sp)` (blob base sp+24 -> word 23), not the
#    sensor attribute wdr_cache.
# 2. ispcore_frame_channel_streamoff, after tisp_channel_stop of a running channel (stock 0x66dc8, state 3), clears
#    the sensor attribute +156 (again) / +172 (integration_time) and core+0x17c: stock 0x66df4 / 0x66df8 / 0x66dfc.
#    Other exits (channel not running) touch none of them.
# Host test: the streamoff function is compiled with stubs; word 0x17 by source check.  T31_VENDOR_KO=<stock ko> (and
# OBJDUMP) also pins the stock instructions.  --mutate: six source mutants must fail.
d=${1:-$(dirname "$0")/../driver/t31}
t=$d/tx_isp_core.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31] [--mutate]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ "$2" = --mutate ]; then
	n=0
	for m in 's/TISP_SI_WORD_WDR_CACHE, isp_dev->wdr_mode);/TISP_SI_WORD_WDR_CACHE, sensor_attr->wdr_cache);/' \
		's/^            attr->again = 0;$//' \
		's/^            attr->integration_time = 0;$//' \
		's/^        isp_dev->wdr_mode = 0;$//' \
		's/^            attr->integration_time = 0;$/            attr->integration_time_short = 0;/' \
		's/^    if (dispatch->state == 4) {$/    isp_dev->wdr_mode = 0; if (dispatch->state == 4) {/'; do
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_core.c"
		cmp -s "$t" "$w/tx_isp_core.c" && { echo "check_t31_wdr_state_1813: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if T31_VENDOR_KO= T31_OEM_KO= sh "$0" "$w" >/dev/null 2>&1; then echo "check_t31_wdr_state_1813: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; n=$((n + 1))
	done
	echo "check_t31_wdr_state_1813: $n mutants caught"; exit 0
fi
# 1. word 0x17 source, inside tisp_fill_sensor_info_blob
awk '/^static int tisp_fill_sensor_info_blob\(/{on=1} on{print} on&&/^}$/{exit}' "$t" | tr -s ' \t\n' ' ' |
	grep -q 'tisp_si_set_word(info, TISP_SI_WORD_WDR_CACHE, isp_dev->wdr_mode);' ||
	{ echo "check_t31_wdr_state_1813: tisp_fill_sensor_info_blob word 0x17 is not isp_dev->wdr_mode (stock 0x69088)"; exit 1; }
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
awk '/^int ispcore_frame_channel_streamoff\(struct tx_isp_channel_config \*dispatch\)$/{on=1} on{print} on&&/^}$/{exit}' "$t" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "check_t31_wdr_state_1813: ispcore_frame_channel_streamoff not found"; exit 1; }
cat > "$w/t.c" <<'EOF'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#define BUILD_BUG_ON(c) _Static_assert(!(c), #c)
#define pr_info(...) do { } while (0)
struct tx_isp_sensor_attribute { unsigned char pad[156]; uint32_t again, dgain; unsigned char p2[8]; uint32_t integration_time;
	unsigned char p3[44]; uint32_t integration_time_short, max_again_short, again_short; };
struct tx_isp_video_in { struct tx_isp_sensor_attribute *attr; };
struct tx_isp_sensor { struct tx_isp_video_in video; };
struct tx_isp_dev { uint32_t wdr_mode; struct tx_isp_sensor *sensor; };
struct tx_isp_channel_config { uint32_t channel_id; int state; };
static struct tx_isp_dev dev, *ourISPdev = &dev;
static int stops, stop_wdr = -1;
int tisp_channel_stop(uint32_t ch) { (void)ch; stops++; stop_wdr = (int)dev.wdr_mode; return -110; }
static int ispcore_bypass_enabled(struct tx_isp_dev *d) { (void)d; return 0; }
#include "fn.c"
static struct tx_isp_sensor_attribute a, ref;
int main(void)
{
	struct tx_isp_sensor s = { { &a } };
	struct tx_isp_channel_config c = { 1, 4 };
	int st, bad = 0;

	/* running channel: stop, state 3, again/integration_time/wdr_mode cleared, nothing else */
	memset(&a, 0x5a, sizeof(a)); ref = a; ref.again = 0; ref.integration_time = 0;
	dev.sensor = &s; dev.wdr_mode = 1;
	if (ispcore_frame_channel_streamoff(&c) != -110 || stops != 1 || c.state != 3 || dev.wdr_mode != 0 ||
	    stop_wdr != 1 || memcmp(&a, &ref, sizeof(a))) { printf("FAIL running channel\n"); bad = 1; }
	/* channel not running (states 0..3, 5): no stop, nothing cleared */
	for (st = 0; st < 6; st++) {
		if (st == 4)
			continue;
		memset(&a, 0x5a, sizeof(a)); ref = a; dev.wdr_mode = 1; c.state = st; stops = 0;
		if (ispcore_frame_channel_streamoff(&c) != 0 || stops || c.state != st || dev.wdr_mode != 1 ||
		    memcmp(&a, &ref, sizeof(a))) { printf("FAIL state %d\n", st); bad = 1; }
	}
	/* running channel without a sensor attribute: wdr_mode still cleared, no crash */
	s.video.attr = NULL; dev.wdr_mode = 1; c.state = 4; stops = 0;
	if (ispcore_frame_channel_streamoff(&c) != -110 || stops != 1 || dev.wdr_mode != 0) { printf("FAIL no attr\n"); bad = 1; }
	return bad;
}
EOF
$CC -std=gnu11 -w -o "$w/t" "$w/t.c" || { echo "check_t31_wdr_state_1813: host build failed"; exit 1; }
"$w/t" || { echo "check_t31_wdr_state_1813: streamoff differs from stock 0x66df4..0x66dfc"; exit 1; }
if [ -n "$T31_VENDOR_KO" ]; then
	OD=${OBJDUMP:-mipsel-linux-objdump}
	$OD -d --no-show-raw-insn --start-address=0x69088 --stop-address=0x69090 "$T31_VENDOR_KO" | grep -c -E 'lw	v0,380\(s0\)|sw	v0,116\(sp\)' |
		grep -qx 2 || { echo "check_t31_wdr_state_1813: stock 0x69088 pin failed"; exit 1; }
	$OD -d --no-show-raw-insn --start-address=0x66df4 --stop-address=0x66e00 "$T31_VENDOR_KO" |
		grep -c -E 'sw	zero,(156|172)\(s3\)|sw	zero,380\(s0\)' | grep -qx 3 ||
		{ echo "check_t31_wdr_state_1813: stock 0x66df4 pin failed"; exit 1; }
fi
# the expected values above are what the stock code does: both stock functions run in Unicorn (T31_OEM_KO)
if [ -r "${T31_OEM_KO:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$(dirname "$0")/../tools/ko_emu/oracle_t31_wdr_state_1813.py" "$T31_OEM_KO" ||
		{ echo "check_t31_wdr_state_1813: the stock module does something else"; exit 1; }
else
	echo "check_t31_wdr_state_1813: SKIP (stock run not done: T31_OEM_KO / python3 unicorn+pyelftools missing)"
fi
echo "check_t31_wdr_state_1813: ok"
