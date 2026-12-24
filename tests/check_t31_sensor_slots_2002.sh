#!/bin/sh
# check_t31_sensor_slots_2002.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2002)
# Stock tx-isp-t31.ko latches seven sensor values (ispcore +0x180, 8 bytes each) and sends them from the frame-start
# work / the IRQ thread: AGAIN 0x2000007, AGAIN_SHORT 0x2000008, DGAIN 0x2000009, INT_TIME 0x2000005,
# INT_TIME_SHORT 0x2000006, (VFLIP 0x2000010, thread only), EXPO 0x2000016; the thread also sends LOGIC 0x2000015.
# The open driver never sent AGAIN_SHORT, DGAIN, INT_TIME_SHORT and LOGIC.
# 1. host model: driver/t31/tx_isp_t31_sensor_slots.h (latch only on change, send order, flags cleared, slot 5 kept)
#    against the stock table; with T31_OEM_KO set the table is read from the ko (t31_sensor_slots_ko.py).
# 2. source: the AE setters latch through tx_isp_t31_sensor_slot_set, the worker drains and sends, the ISR asks for LOGIC.
# --mutate: mutants of the header and of the sources must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_sensor_slots_2002
h=$d/tx_isp_t31_sensor_slots.h; m=$d/tx_isp_module.c; t=$d/tx_isp_tuning.c
[ -f "$h" ] && [ -f "$m" ] && [ -f "$t" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r file expr; do
		[ -n "$file" ] || continue
		w=$(mktemp -d)
		cp "$h" "$m" "$t" "$w/"
		sed -i "$expr" "$w/$file"
		cmp -s "$d/$file" "$w/$file" && { echo "$n: mutation did not apply: $file $expr"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $file $expr"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
tx_isp_t31_sensor_slots.h|s/= 0x2000008,/= 0x2000007,/
tx_isp_t31_sensor_slots.h|s/\[T31_SLOT_DGAIN\]\([[:space:]]*\)= 0x2000009/[T31_SLOT_DGAIN]\1= 0x200000a/
tx_isp_t31_sensor_slots.h|s/\[T31_SLOT_IT_SHORT\]\([[:space:]]*\)= 0x2000006/[T31_SLOT_IT_SHORT]\1= 0x2000005/
tx_isp_t31_sensor_slots.h|s/#define T31_SENSOR_EVENT_LOGIC 0x2000015u/#define T31_SENSOR_EVENT_LOGIC 0x2000014u/
tx_isp_t31_sensor_slots.h|s/if (\*attr_word == val)/if (0)/
tx_isp_t31_sensor_slots.h|s/slots\[i\].flag = 0;//
tx_isp_t31_sensor_slots.h|s/ || i == T31_SLOT_VFLIP//
tx_isp_t31_sensor_slots.h|s/slots\[slot\].val = val;//
tx_isp_t31_sensor_slots.h|s/^\tT31_SLOT_DGAIN,/\tT31_SLOT_X,/;s/^\tT31_SLOT_IT,/\tT31_SLOT_DGAIN,/;s/^\tT31_SLOT_X,/\tT31_SLOT_IT,/
tx_isp_tuning.c|s/tx_isp_t31_sensor_slot_set(T31_SLOT_IT_SHORT, param);/ourISPdev->sensor->attr.integration_time_short = param;/
tx_isp_tuning.c|s/tx_isp_t31_sensor_slot_set(T31_SLOT_AGAIN_SHORT, param);/ourISPdev->sensor->attr.again_short = param;/
tx_isp_tuning.c|s/tx_isp_t31_sensor_slot_set(T31_SLOT_DGAIN, (uint32_t)(uint16_t)dgain_code);/ourISPdev->sensor->attr.dgain = (uint16_t)dgain_code;/
tx_isp_module.c|s/        nevt = t31_sensor_slots_drain(evt, &logic);/        nevt = 0;/
tx_isp_module.c|s/            ret = ops->sensor->ioctl(sensor_sd, evt\[i\].event, &v);/            ret = 0;/
tx_isp_module.c|s/            ops->sensor->ioctl(sensor_sd, TX_ISP_EVENT_SENSOR_LOGIC, &zero);//
tx_isp_module.c|s/        t31_sensor_logic_pending = true;//
tx_isp_module.c|s/    bool thread_wake = status & (BIT(13) | BIT(27) | BIT(29));/    bool thread_wake = status \& BIT(12);/
tx_isp_module.c|s/            t31_expo_fs_pending = true;/            ;/
tx_isp_module.c|s/        word = &sensor->attr.dgain;/        word = \&sensor->attr.again;/
tx_isp_module.c|s/        if (!expo \&\& !logic_once)/        if (!expo)/
M
	echo "$n: $k mutants caught"; exit 0
fi
fail=0
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
cat > "$w/t.c" <<'T'
#include <stdio.h>
#include <string.h>
#include "tx_isp_t31_sensor_slots.h"
static int fails;
#define EXPECT(c, msg) do { if (!(c)) { printf("  FAIL %s (line %d)\n", msg, __LINE__); fails++; } } while (0)
int main(int argc, char **argv)
{
	/* stock: fs work jump table .rodata 0x3b80, thread 0x3b9c (tx-isp-t31.ko 86b9235f and b5ba5fa8) */
	static const unsigned int stock[7] = { 0x2000007, 0x2000008, 0x2000009, 0x2000005, 0x2000006, 0x2000010, 0x2000016 };
	struct t31_sensor_slot s[T31_SLOT_COUNT];
	struct t31_sensor_evt e[T31_SLOT_COUNT];
	unsigned int attr[T31_SLOT_COUNT], i, k;

	EXPECT(T31_SLOT_COUNT == 7, "seven slots");
	EXPECT(T31_SLOT_AGAIN == 0 && T31_SLOT_AGAIN_SHORT == 1 && T31_SLOT_DGAIN == 2 && T31_SLOT_IT == 3 &&
	       T31_SLOT_IT_SHORT == 4 && T31_SLOT_VFLIP == 5 && T31_SLOT_EXPO == 6, "slot numbers");
	for (i = 0; i < 7; i++)
		EXPECT(t31_sensor_slot_event[i] == stock[i], "slot event");
	EXPECT(T31_SENSOR_EVENT_LOGIC == 0x2000015u, "LOGIC event");
	if (argc > 1) {		/* table read from the ko: "name e0..e6" */
		FILE *f = fopen(argv[1], "r");
		char name[16], tok[7][16];
		int lines = 0;
		while (f && fscanf(f, "%15s", name) == 1) {
			if (!strcmp(name, "logic")) {
				unsigned int v = 0;
				EXPECT(fscanf(f, "%x", &v) == 1 && v == T31_SENSOR_EVENT_LOGIC, "ko LOGIC event");
				lines++;
				continue;
			}
			for (i = 0; i < 7; i++) {
				unsigned int v = 0;
				if (fscanf(f, "%15s", tok[i]) != 1) { EXPECT(0, "ko table short"); break; }
				if (!strcmp(tok[i], "-")) {
					EXPECT(i == T31_SLOT_VFLIP && !strcmp(name, "fs"), "ko: only the fs work skips slot 5");
					continue;
				}
				sscanf(tok[i], "%x", &v);
				EXPECT(v == t31_sensor_slot_event[i], "ko slot event");
			}
			lines++;
		}
		EXPECT(lines == 3, "ko: fs, thread and logic lines");
		if (f) fclose(f);
	}
	/* latch: only a changed value, attribute updated */
	memset(s, 0, sizeof(s)); memset(attr, 0, sizeof(attr));
	EXPECT(!t31_sensor_slot_latch(s, T31_SLOT_DGAIN, &attr[T31_SLOT_DGAIN], 0), "equal value is not latched");
	EXPECT(!s[T31_SLOT_DGAIN].flag, "no flag for an equal value");
	EXPECT(t31_sensor_slot_latch(s, T31_SLOT_DGAIN, &attr[T31_SLOT_DGAIN], 0x40), "changed value latches");
	EXPECT(attr[T31_SLOT_DGAIN] == 0x40 && s[T31_SLOT_DGAIN].flag == 1 && s[T31_SLOT_DGAIN].val == 0x40, "latch stores");
	EXPECT(t31_sensor_slots_take(s, e) == 1 && e[0].event == 0x2000009 && e[0].val == 0x40, "DGAIN sent");
	EXPECT(t31_sensor_slots_take(s, e) == 0, "sent once");
	EXPECT(!t31_sensor_slot_latch(s, T31_SLOT_DGAIN, &attr[T31_SLOT_DGAIN], 0x40), "same value again: nothing");
	/* all slots latched: stock order, slot 5 stays latched */
	for (i = 0; i < 7; i++)
		t31_sensor_slot_latch(s, i, &attr[i], 0x100 + i);
	k = t31_sensor_slots_take(s, e);
	EXPECT(k == 6, "six events");
	{
		static const unsigned int order[6] = { 0, 1, 2, 3, 4, 6 };
		for (i = 0; i < 6 && i < k; i++)
			EXPECT(e[i].event == stock[order[i]] && e[i].val == 0x100 + order[i], "send order / value");
	}
	EXPECT(s[T31_SLOT_VFLIP].flag == 1, "slot 5 is not consumed");
	for (i = 0; i < 7; i++)
		EXPECT(i == T31_SLOT_VFLIP || !s[i].flag, "flags cleared");
	/* WDR pair: short gain + short time */
	t31_sensor_slot_latch(s, T31_SLOT_IT_SHORT, &attr[T31_SLOT_IT_SHORT], 33);
	t31_sensor_slot_latch(s, T31_SLOT_AGAIN_SHORT, &attr[T31_SLOT_AGAIN_SHORT], 7);
	s[T31_SLOT_VFLIP].flag = 0;
	k = t31_sensor_slots_take(s, e);
	EXPECT(k == 2 && e[0].event == 0x2000008 && e[0].val == 7 && e[1].event == 0x2000006 && e[1].val == 33, "short pair");
	return fails != 0;
}
T
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	python3 "$here/t31_sensor_slots_ko.py" "$T31_OEM_KO" > "$w/ko.txt" || { echo "$n: cannot read the slot tables of $T31_OEM_KO"; exit 1; }
	ko=$w/ko.txt
fi
$CC -Wall -Werror -I"$d" -o "$w/t" "$w/t.c" || { echo "$n: host model does not compile"; exit 1; }
"$w/t" $ko || { echo "$n: host model differs from the stock slot table"; fail=1; }
fn() { awk -v f="$2" '$0 == f {on=1} on{print} on&&/^}/{exit}' "$1"; }
# AE side: the three setters latch (stock sensor_set_integration_time_short / _analog_gain_short / _digital_gain)
fn "$t" 'static int data_b2ef8(uint32_t param, int flag)' | grep -q 'tx_isp_t31_sensor_slot_set(T31_SLOT_IT_SHORT, param);' ||
	{ echo "$n: data_b2ef8 does not latch the short integration time"; fail=1; }
fn "$t" 'static int data_b2f08(uint32_t param, int flag)' | grep -q 'tx_isp_t31_sensor_slot_set(T31_SLOT_AGAIN_SHORT, param);' ||
	{ echo "$n: data_b2f08 does not latch the short analog gain"; fail=1; }
fn "$t" 'static uint32_t tisp_set_sensor_digital_gain_short(uint32_t requested_gain)' |
	grep -q 'tx_isp_t31_sensor_slot_set(T31_SLOT_DGAIN, (uint32_t)(uint16_t)dgain_code);' ||
	{ echo "$n: tisp_set_sensor_digital_gain_short does not latch the sensor digital gain"; fail=1; }
# module: slot -> attribute word, pending flag, drain + send in the worker, LOGIC from the thread wake-up bits
s=$(fn "$m" 'void tx_isp_t31_sensor_slot_set(unsigned int slot, unsigned int val)')
echo "$s" | grep -A1 'case T31_SLOT_AGAIN_SHORT:' | grep -q 'word = &sensor->attr.again_short;' &&
	echo "$s" | grep -A1 'case T31_SLOT_DGAIN:' | grep -q 'word = &sensor->attr.dgain;' &&
	echo "$s" | grep -A1 'case T31_SLOT_IT_SHORT:' | grep -q 'word = &sensor->attr.integration_time_short;' ||
	{ echo "$n: tx_isp_t31_sensor_slot_set: slot / attribute word mapping"; fail=1; }
echo "$s" | grep -q 't31_expo_fs_pending = true;' || { echo "$n: a latched slot does not ask for the next wake-up"; fail=1; }
s=$(fn "$m" 'static void sensor_expo_work_func(struct work_struct *work)')
echo "$s" | grep -q 'nevt = t31_sensor_slots_drain(evt, &logic);' &&
	echo "$s" | grep -q 'ret = ops->sensor->ioctl(sensor_sd, evt\[i\].event, &v);' ||
	{ echo "$n: sensor_expo_work_func does not send the latched slots"; fail=1; }
echo "$s" | grep -q 'ops->sensor->ioctl(sensor_sd, TX_ISP_EVENT_SENSOR_LOGIC, &zero);' ||
	{ echo "$n: sensor_expo_work_func does not send LOGIC"; fail=1; }
echo "$s" | grep -q 'if (!expo && !logic_once)' || { echo "$n: a LOGIC / slot-only pass is not run"; fail=1; }
s=$(fn "$m" 'void tx_isp_t31_expo_irq(u32 status, bool expo_fs)')
echo "$s" | grep -q 'bool thread_wake = status & (BIT(13) | BIT(27) | BIT(29));' &&
	echo "$s" | grep -q 't31_sensor_logic_pending = true;' ||
	{ echo "$n: the core ISR does not request LOGIC on the stock thread wake-up bits 13 / 27 / 29"; fail=1; }
[ $fail -eq 0 ] && echo "$n: OK${ko:+ (stock table read from the ko)}"
exit $fail
