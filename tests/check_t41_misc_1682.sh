#!/bin/sh
# check_t41_misc_1682.sh [--mutate]   (openimp #1682, #1683, #539)
# T41 subdev_sensor_ops_release_all_sensor / ispcore_frame_channel1_debug_qbuf vs stock tx-isp-t41.ko a7149dfe
# (0x63ec / 0x6f618): a NULL subdev returns -EINVAL (stock delay-slot v0, #1682) and the debug op gets the 3-word
# record {Y, UV, channel+24} (#1683).  Source guard; oracle (T41_OEM_KO + T41_RECOVERED_O + python3
# unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t41_misc_1682.py (every stock instruction must run).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
body() { awk "/^int32_t $1\\(.*\\)\$/{p=1} p{print} p&&/^}/{exit}" "$2"; }
src() {
	body subdev_sensor_ops_release_all_sensor "$1" | grep -A1 'if (sd == 0)' | grep -q 'return -22;' ||
		{ echo "check_t41_misc_1682: release_all_sensor NULL subdev does not return -EINVAL like stock"; return 1; }
	b=$(body ispcore_frame_channel1_debug_qbuf "$1")
	echo "$b" | grep -q 'uint32_t flags = 0, wa, ha, size, rec\[3\];' && echo "$b" | grep -q 'rec\[2\] = \*(uint32_t \*)(chan + 24);' ||
		{ echo "check_t41_misc_1682: channel1_debug_qbuf does not pass the stock 3-word record"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for e in '/^int32_t subdev_sensor_ops_release_all_sensor(/,/return -22;/s/return -22;/return 0;/' 's/rec\[2\] = \*(uint32_t \*)(chan + 24);/rec[2] = 0;/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_misc_1682: mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_misc_1682: mutant survived: $e"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_misc_1682: $n/$n source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_misc_1682: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_misc_1682.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-1000}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_misc_1682: oracle FAIL: $out"; exit 1; }
echo "check_t41_misc_1682: oracle ok (release_all_sensor, channel1_debug_qbuf: vendor == ours, all stock instructions run)"
