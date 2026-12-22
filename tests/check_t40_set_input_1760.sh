#!/bin/sh
# check_t40_set_input_1760.sh [--mutate]   (openimp #1760, #539)
# T40 subdev_sensor_ops_set_input: the lift returned 0 for NULL arguments (stock -EINVAL) and, on a select with a sensor
# already active on the input, skipped both stock steps (same sensor: return 0; other sensor: release it first).  The
# function is readable C on the VIN structs now.  Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every
# source mutant must fail.  Behaviour proof: tools/ko_emu/oracle_t40_set_input_539.py when T40_OEM_KO and
# T40_RECOVERED_NOINL_O are set, else only the source guard (a SKIP is an error with T40_ORACLE_STRICT=1).
# No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_set_input_1760: $f not readable"; exit 1; }
src() {
	body=$(awk '/^struct t40_vin_stream_sensor \{$/{p=1} /^struct t40_vin_stream_dev \{$/{p=1} /^int32_t subdev_sensor_ops_set_input\(void \*vin_arg, int32_t \*in\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_set_input_1760: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_set_input_1760: $what"; r=1; }
	done <<'LIST'
1@sensor event callback is not at +0x80@    uint8_t reserved_000[0x80];
1@sensor index is not at +0x118@    uint8_t reserved_100[0x118 - 0x100];
1@sensor list entry is not at +0x120@    uint8_t reserved_11c[0x120 - 0x11c];
1@sensor slot is not at +0x17c@    uint8_t reserved_128[0x17c - 0x128];
1@sensor name is not at +0x18c@    uint8_t reserved_17e[0x18c - 0x17e];
1@select block is not at +0x2d0@    uint8_t reserved_190[0x2d0 - 0x190];
1@size words are not at +0x30c@    uint8_t reserved_308[0x30c - 0x308];
1@VIN event callback is not at +0x80@    uint8_t reserved_03c[0x80 - 0x3c];
2@NULL arguments or an unknown input do not return -EINVAL@        return -EINVAL;
1@an already selected sensor is not left alone@        if (in[0] != 0 && sensor->index == input)
1@streaming input is not refused@        if (vin->state[input] == 4) {
1@release does not notify the VIN@        ret = vin->event ? vin->event(vin, 0x1000000, in) : -ENOIOCTLCMD;
1@release does not clear the slot@        vin->sensor[in[1]] = NULL;
1@release does not stop the sensor@        ret = sensor->event(sensor, 0x1000001, NULL);
1@release-only call goes on to select@    if (in[0] == 0)
1@list walk is not under the VIN mutex@    private_mutex_lock((struct mutex *)vin->lock);
1@list walk is not under the VIN mutex@    private_mutex_unlock((struct mutex *)vin->lock);
1@unknown input is not refused@    if (vin->input_num != 1 && sensor->index != (uint32_t)in[1]) {
1@sensor is not stored in its slot@    vin->sensor[sensor->slot] = sensor;
1@select does not hand over the sensor block@    ret = sensor->event(sensor, 0x1000001, sensor->input_cfg);
1@select reply is not the size word@    in[1] = (int32_t)(((sensor->size_hi << 16) & 0x7fff0000) | sensor->size_lo);
0@raw offsets are back@(char*)arg1 +
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_set_input_1760: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_set_input_1760: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_set_input_1760: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^        if (in\[0\] != 0 && sensor->index == input)$/        if (sensor->index == input)/
s/^        vin->sensor\[in\[1\]\] = NULL;$//
s/^    if (in\[0\] == 0)$/    if (in[0] == 1)/
s/^    vin->sensor\[sensor->slot\] = sensor;$/    vin->sensor[sensor->index] = sensor;/
s/^    uint8_t reserved_128\[0x17c - 0x128\];$/    uint8_t reserved_128[0x180 - 0x128];/
s/^    uint8_t reserved_03c\[0x80 - 0x3c\];$/    uint8_t reserved_03c[0x84 - 0x3c];/
s/^    private_mutex_unlock((struct mutex \*)vin->lock);$//
MUT
	echo "check_t40_set_input_1760: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_set_input_1760: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_set_input_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_set_input_1760: oracle FAIL"; exit 1; }
echo "check_t40_set_input_1760: oracle ok (stock == ours)"
