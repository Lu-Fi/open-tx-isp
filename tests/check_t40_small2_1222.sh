#!/bin/sh
# check_t40_small2_1222.sh [--mutate]   (openimp #539, #1734, #1735)
# T40 tisp_lsc_get_wlut_times, tx_isp_vin_init, tx_isp_sensor_release_sensor, __frame_channel_vb2_streamoff and
# tx_isp_switch_bin are readable C rebuilt from the stock tx-isp-t40.ko.  Fixed on the way: the stream-off log lines
# carry the stock text (#1734), the sensor core init gets the init argument in the source (#1735).
# Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_small2_1222.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the source guard
# (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_small2_1222: $f not readable"; exit 1; }
src() {
	body=$(awk '/^void\* tisp_lsc_get_wlut_times\(uint32_t a0, uintptr_t a1\)$/{p=1}
		/^int64_t tx_isp_vin_init\(uintptr_t a0, uintptr_t a1\)$/{p=1}
		/^int32_t tx_isp_sensor_release_sensor\(uintptr_t a0, uint32_t a1\)$/{p=1}
		/^int32_t __frame_channel_vb2_streamoff\(uintptr_t a0, uint32_t a1\)$/{p=1}
		/^uint32_t tx_isp_switch_bin_isra_22\(uint32_t a0, uintptr_t a1, uint32_t a2\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_small2_1222: functions not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_small2_1222: $what"; r=1; }
	done <<'LIST'
1@LSC count is not suppressed by status bit 1@    if (status & 2) {
1@LSC count is not the byte lsc_lut_write_times[sensor]@        *times = ((const uint8_t *)&lsc_lut_write_times)[a0];
1@sensor core init does not get the init argument (#1735)@            ret = ((int32_t (*)(uintptr_t, uintptr_t))(uintptr_t)core[1])(sd, a1);
1@VIN state is not 3 (enable) / 2@    state[initarg[1]] = initarg[0] ? 3 : 2;
1@VIN init without a sensor does not print stock line 388@        isp_printf(1, t40_1146_28, t40_1146_29, 388);
1@release does not copy 100 bytes from the caller@    if (private_copy_from_user(info, (const void __user *)(uintptr_t)a1, 100)) {
1@release does not send command 0x2000001@        ret = ((int32_t (*)(uintptr_t, uint32_t, void *))(uintptr_t)sensor[2])(sd, 0x2000001, info);
1@release does not pass over -ENOIOCTLCMD@        if (ret && ret != -515)
1@stream-off does not wait 21 times for the done count@    for (waits = 0; waits < 21 && *done_count < *num_buffers; waits++) {
1@stream-off wait line is not the stock text (#1734)@            printk("wait stop  q->num_buffers=%d q->done_count=%d\n", *num_buffers, *done_count);
1@stream-off end line is not the stock text (#1734)@    printk("streamoff stop\357\274\201\357\274\201\n");
1@stream-off does not set channel state 3@    *(uint32_t *)(chan + 740) = 3;
1@switch-bin copy error does not print stock line 1183@        isp_printf(2, t40_1138_16, t40_1138_17, 1183, t40_1138_17, 1183);
1@switch-bin inactive input does not print stock line 1193@        isp_printf(2, t40_1138_18, t40_1138_17, 1193, t40_1138_17, 1193);
1@switch-bin does not require input state 4@    if (*(uint32_t *)(dev + 296 + a0 * 4) != 4) {
1@switch-bin failure does not print stock line 1197@        isp_printf(1, t40_1146_66, t40_1146_67, 1197);
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_small2_1222: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_small2_1222: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_small2_1222: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    if (status \& 2) {/    if (status \& 1) {/
s/(uintptr_t)core\[1\])(sd, a1);/(uintptr_t)core[1])(sd);/
s/    state\[initarg\[1\]\] = initarg\[0\] ? 3 : 2;/    state[initarg[1]] = initarg[0] ? 2 : 3;/
s/        if (ret \&\& ret != -515)/        if (ret)/
s/waits < 21 \&\& \*done_count < \*num_buffers/waits < 20 \&\& *done_count < *num_buffers/
s/printk("wait stop  q->num_buffers=%d q->done_count=%d\\n"/printk("Bypass : %d\\n"/
s/t40_1138_17, 1193, t40_1138_17, 1193);/t40_1138_17, 1183, t40_1138_17, 1183);/
s/    if (\*(uint32_t \*)(dev + 296 + a0 \* 4) != 4) {/    if (*(uint32_t *)(dev + 296 + a0 * 4) != 3) {/
MUT
	echo "check_t40_small2_1222: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_small2_1222: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_small2_1222.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
[ "$(echo "$out" | grep -c ' 0 mismatches; vendor insns run')" = 5 ] || { echo "$out" | tail -6; echo "check_t40_small2_1222: oracle FAIL"; exit 1; }
echo "$out" | grep -q "hand spec tx_isp_switch_bin (#2610): 400 cases, 0 wrong" || { echo "$out" | tail -2; echo "check_t40_small2_1222: hand spec FAIL"; exit 1; }
echo "check_t40_small2_1222: oracle ok (stock == ours, five functions)"
