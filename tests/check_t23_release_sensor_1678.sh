#!/bin/sh
# check_t23_release_sensor_1678.sh [--mutate] [repo root]   (Lu-Fi/openimp #1678)
# T23 subdev_sensor_ops_ioctl 0x2000001 (stock subdev_sensor_ops_release_sensor, tx-isp-t23.ko 8237acb1 0x4ea8-0x4fb4):
# 1. source guard: the list walk ends at the head (VIN+0xdc), the mutex is released before the "active" error,
#    an I2C release returns 0, and no `break` falls through into 0x2000002;
# 2. with T23_OEM_KO + T23_CORE_O (+ unicorn): tools/ko_emu/oracle_t23_release_sensor.py, 2000 random VIN lists, and
#    --ioctl: commands 0x2000003, 0x2000005..0x2000012 and the default sensor-ioctl dispatch (callbacks trapped).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
root=${1:-$(dirname "$0")/..}; f=$root/driver/t23/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [repo root]" >&2; exit 2; }
run() {
	b=$(sed -n '/^    case 0x2000001:$/,/^    case 0x2000002:$/p' "$1")
	[ -n "$b" ] || { echo "check_t23_release_sensor_1678: case 0x2000001 not found"; return 1; }
	r=0
	echo "$b" | grep -q 'node != head; node = \*(uintptr_t \*)node)' || { echo "check_t23_release_sensor_1678: list walk without the head test"; r=1; }
	echo "$b" | grep -A1 'OEM 0x4f48: the active sensor' | grep -q 'private_mutex_unlock(s1_val + 0xe8);' || { echo "check_t23_release_sensor_1678: active-sensor error keeps the mutex"; r=1; }
	echo "$b" | grep -A1 'private_i2c_unregister_device(s4_val);' | grep -q 'return 0;' || { echo "check_t23_release_sensor_1678: I2C release does not return 0"; r=1; }
	echo "$b" | grep -q '^                break;$' && { echo "check_t23_release_sensor_1678: break in the release case (falls into 0x2000002)"; r=1; }
	return $r
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
	for m in 's/node != head; node = \*(uintptr_t \*)node)/node != 0; node = *(uintptr_t *)node)/' \
		'/OEM 0x4f48: the active sensor/{n;s/private_mutex_unlock(s1_val + 0xe8);/;/}' \
		'/private_i2c_unregister_device(s4_val);/{n;s/return 0;/return -22;/}' \
		'/^            if (v0_tmp == 2)$/i\                break;'; do
		n=$((n + 1)); sed "$m" "$f" > "$tmp/m.c"
		cmp -s "$f" "$tmp/m.c" && { echo "check_t23_release_sensor_1678: mutation $n did not apply"; exit 1; }
		run "$tmp/m.c" >/dev/null && { echo "check_t23_release_sensor_1678: mutation $n not detected"; exit 1; }
	done
	echo "check_t23_release_sensor_1678: $n mutations detected"
fi
echo "check_t23_release_sensor_1678: source ok"
if [ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$root/tools/ko_emu/oracle_t23_release_sensor.py" "$T23_OEM_KO" "$T23_CORE_O" --n "${N:-2000}" || { echo "check_t23_release_sensor_1678: oracle FAIL"; exit 1; }
	python3 "$root/tools/ko_emu/oracle_t23_release_sensor.py" "$T23_OEM_KO" "$T23_CORE_O" --ioctl --n "${N:-2000}" || { echo "check_t23_release_sensor_1678: oracle --ioctl FAIL"; exit 1; }
else
	echo "check_t23_release_sensor_1678: oracle SKIP (T23_OEM_KO / T23_CORE_O / unicorn missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1
fi
