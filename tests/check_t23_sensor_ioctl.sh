#!/bin/sh
# check_t23_sensor_ioctl.sh [--mutate] [driver/t23]   (Lu-Fi/openimp #1118)
# T23 subdev_sensor_ops_ioctl against the stock tx-isp-t23.ko (md5 5f3ea370, 0x4a78-0x4fc8):
# 1. the active sensor is the POINTER at VIN + 0xe4 (OEM 0x4aac lw a0,228(a0)), not its address;
# 2. register (SBUS 1) copies the record i2c address into i2c_board_info.addr (OEM 0x4ca4 lw v0,60(s0); sh v0,38(sp));
# 3. SBUS type 2 is refused (OEM loads 216(NULL)); no fixed bogus record address;
# 4. register calls ops->core->init (OEM 0x4d34-0x4d4c), sensor passthrough calls ops->sensor->ioctl(sd, cmd, arg)
#    (OEM 0x4bac-0x4bcc) and maps -ENOIOCTLCMD (-515) to 0.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}; f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
run() {
	body=$(awk '/^int32_t subdev_sensor_ops_ioctl\(void \*arg1, int32_t arg2, int32_t \*arg3\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t23_sensor_ioctl: function not found"; return 1; }
	bad=0
	echo "$body" | grep -q 'active_sensor = \*(void \*\*)((char \*)arg1 + 0xe4);' || { echo "check_t23_sensor_ioctl: active sensor is not the pointer at +0xe4"; bad=1; }
	echo "$body" | grep -q '\*(uint16_t \*)(var_40 + 0x16) = \*(uint16_t \*)((char \*)s0_val + 0x3c);' || { echo "check_t23_sensor_ioctl: i2c address not copied"; bad=1; }
	echo "$body" | grep -q '0x8fa60018' && { echo "check_t23_sensor_ioctl: SBUS type 2 uses the bogus fixed address"; bad=1; }
	echo "$body" | grep -q 't23_sbus2_fmt' || { echo "check_t23_sensor_ioctl: SBUS type 2 not refused"; bad=1; }
	echo "$body" | grep -q 'result = ((int32_t (\*)(void \*, int32_t, int32_t \*))v0_tmp)(active_sensor, arg2, arg3);' || { echo "check_t23_sensor_ioctl: passthrough is not sensor->ioctl(sd, cmd, arg)"; bad=1; }
	echo "$body" | grep -q 'if (result != -515)' || { echo "check_t23_sensor_ioctl: -ENOIOCTLCMD not mapped"; bad=1; }
	echo "$body" | grep -q 's4_val = \*(uintptr_t \*)((char \*)s2_val + 0x8);' || { echo "check_t23_sensor_ioctl: registered print does not use the subdev name"; bad=1; }
	return $bad
}
run "$f" || exit 1
echo "check_t23_sensor_ioctl: ok (#1118 active sensor pointer, i2c addr, SBUS 2 refused, core init, sensor ioctl)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/active_sensor = \*(void \*\*)((char \*)arg1 + 0xe4);/active_sensor = (void *)((char *)arg1 + 0xe4);/' \
	 's/if (result != -515)/if (result != -35)/' \
	 's/(active_sensor, arg2, arg3);/(active_sensor, arg3);/'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "check_t23_sensor_ioctl: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t23_sensor_ioctl: mutation $n not detected"; exit 1; }
done
echo "check_t23_sensor_ioctl: $n mutations detected"
