#!/bin/sh
# check_t40_bringup_2135.sh [driver/t40]   (Lu-Fi/openimp #2135)
# No value of the first bring-up sensor in the live paths of the T40 module: gc4653 GPIOs only in the bring-up build, delays of 0
# copied as in stock sensor_init (0x10d4c lhu 186 / 188 / 190 / 268), STREAMON refused without a sensor attribute.
d=${1:-$(dirname "$0")/../driver/t40}; r=$d/tx_isp_t40_recovered.c; b=0
[ -f "$r" ] || { echo "usage: $0 [driver/t40]" >&2; exit 2; }
grep -B1 'strncmp(seeded.name, "gc4653"' "$r" | grep -q '^#ifdef TX_ISP_T40_BRINGUP_PARAMS' || { echo "FAIL: a gc4653 with GPIO 0 gets the reset pin of the bring-up board"; b=1; }
grep -q 'input.name, "gc4653"' "$r" && { echo "FAIL: the input name is made up"; b=1; }
for o in 0xba 0xbc 0xbe 0x10c; do
	grep -q "regtrace_attr_u16_or(attr, $o, 0)" "$r" || { echo "FAIL: a zero at sensor attribute + $o is replaced"; b=1; }
done
awk '/^static int regtrace_core_event_stream_excl\(/ { p = 1 } p && /!t40_sensor_attr_bound\(\)/ { a = NR } p && /regtrace_core_event_stream\(pad_arg, enable\)/ { c = NR } p && /^}/ { exit !(a && a < c) }' "$r" ||
	{ echo "FAIL: STREAMON without a sensor starts with a made-up attribute"; b=1; }
[ $b = 0 ] && echo "check_t40_bringup_2135: ok"
exit $b
