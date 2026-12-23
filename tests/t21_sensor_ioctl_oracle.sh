#!/bin/sh
# t21_sensor_ioctl_oracle.sh: openimp #539 #1881 in Unicorn (tools/ko_emu/oracle_t21_sensor_ioctl.py): vendor vs ours
# for the T21 VIN subdev_sensor_ops_ioctl (tx-isp-t21.ko 0x30d0) on the 17 VIN events and commands outside them:
# register (adapter / subdevice / chip ident / bus type), release (found / active / bus type), enum / get / set
# input, S/G register, forward to the active sensor, -515 -> 0 (call log, return, VIN object, record, sensor
# entries).  The classes our driver handles differently on purpose are listed by the oracle (OWN) and in
# docs/BEYOND_VENDOR.md.  Needs T21_OEM_KO, T21_RECOVERED_O (tx_isp_t21_recovered.o of this tree, Kbuild flags)
# and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_sensor_ioctl_oracle: SKIP (T21_OEM_KO / T21_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t21_sensor_ioctl.py" "$T21_OEM_KO" "$T21_RECOVERED_O" --n "${N:-1500}" || { echo "t21_sensor_ioctl_oracle: FAIL"; exit 1; }
echo "t21_sensor_ioctl_oracle: ok"
