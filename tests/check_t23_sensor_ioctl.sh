#!/bin/sh
# check_t23_sensor_ioctl.sh [--mutate] [driver/t23]   (Lu-Fi/openimp #1118, #539)
# T23 subdev_sensor_ops_ioctl (readable since #539) against the stock tx-isp-t23.ko (0x4a78-0x4fd4), source rules:
# 1. the active sensor is the POINTER at VIN + 0xe4 (OEM 0x4aac lw a0,228(a0)), not its address;
# 2. register (SBUS 1) copies the record i2c address into i2c_board_info.addr (OEM 0x4ca4 lw v0,60(s0); sh v0,38(sp))
#    and adds the sensor at the list TAIL (OEM 0x4d6c-0x4d84);
# 3. SBUS type 2 is refused (OEM loads 216(NULL));
# 4. register calls ops->core->init (OEM 0x4d34-0x4d4c), sensor passthrough calls ops->sensor->ioctl(sd, cmd, arg)
#    (OEM 0x4bac-0x4bcc) and -ENOIOCTLCMD (-515) maps to 0.
# The behaviour proof is tools/ko_emu/oracle_t23_sensor_ioctl_full.py (t23_sensor_ioctl_oracle).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}; f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
run() {
	body=$(awk '/^struct t23_sensor_reg_info \{/{p=1} p{print} p&&/^int32_t subdev_sensor_ops_ioctl\(/{q=1} q&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t23_sensor_ioctl: function not found"; return 1; }
	bad=0
	echo "$body" | grep -q 'sensor = T23_FLD(arg1, T23_VIN_ACTIVE, char \*);' || { echo "check_t23_sensor_ioctl: active sensor is not the pointer at +0xe4"; bad=1; }
	echo "$body" | grep -q '#define T23_VIN_ACTIVE          0xe4' || { echo "check_t23_sensor_ioctl: active sensor offset"; bad=1; }
	echo "$body" | grep -q 'board.addr = info->i2c_addr;' || { echo "check_t23_sensor_ioctl: i2c address not copied"; bad=1; }
	echo "$body" | grep -q 'list_add_tail((struct list_head \*)(sensor + T23_SENSOR_LIST),' || { echo "check_t23_sensor_ioctl: register does not add at the list tail"; bad=1; }
	echo "$body" | grep -q 'isp_printf(1, t23_sbus2_fmt,' || { echo "check_t23_sensor_ioctl: SBUS type 2 not refused"; bad=1; }
	echo "$body" | grep -q 'init(sd, sd + T23_SD_INIT_ARG) == 0' || { echo "check_t23_sensor_ioctl: register does not call core->init"; bad=1; }
	echo "$body" | grep -q 'ret = sensor_ioctl(sensor, arg2, arg3);' || { echo "check_t23_sensor_ioctl: passthrough is not sensor->ioctl(sd, cmd, arg)"; bad=1; }
	echo "$body" | grep -q 'return ret == -ENOIOCTLCMD ? 0 : ret;' || { echo "check_t23_sensor_ioctl: -ENOIOCTLCMD not mapped"; bad=1; }
	echo "$body" | grep -q 'isp_printf(0, "Registered sensor subdevice %s\\n", T23_FLD(sd, T23_SD_NAME, char \*));' || { echo "check_t23_sensor_ioctl: registered print does not use the subdev name"; bad=1; }
	return $bad
}
run "$f" || exit 1
echo "check_t23_sensor_ioctl: ok (#1118 active sensor pointer, i2c addr, list tail, SBUS 2 refused, core init, sensor ioctl)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/sensor = T23_FLD(arg1, T23_VIN_ACTIVE, char \*);/sensor = (char *)arg1 + T23_VIN_ACTIVE;/' \
	 's/return ret == -ENOIOCTLCMD ? 0 : ret;/return ret == -35 ? 0 : ret;/' \
	 's/ret = sensor_ioctl(sensor, arg2, arg3);/ret = sensor_ioctl(sensor, 0, arg3);/' \
	 's/list_add_tail((struct list_head \*)(sensor + T23_SENSOR_LIST),/list_add((struct list_head *)(sensor + T23_SENSOR_LIST),/'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "check_t23_sensor_ioctl: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t23_sensor_ioctl: mutation $n not detected"; exit 1; }
done
echo "check_t23_sensor_ioctl: $n mutations detected"
