#!/bin/sh
# t40_sensor_ioctl_1712_oracle.sh: openimp #1712 / #539 in Unicorn (tools/ko_emu/oracle_t40_sensor_ioctl_1712.py): vendor vs ours
# subdev_sensor_ops_ioctl (VIN sensor ioctl: the 28-entry event dispatch the lift had lost, register / release sensor,
# get/set/enum input, s/g_register, forwards to the active sensor, frame sync start).  Needs
# T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_sensor_ioctl_1712_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_sensor_ioctl_1712.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-1000}" ||
	{ echo "t40_sensor_ioctl_1712_oracle: FAIL"; exit 1; }
echo "t40_sensor_ioctl_1712_oracle: ok"
