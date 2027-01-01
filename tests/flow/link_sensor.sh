#!/bin/sh
# link_sensor.sh DIR SENSOR.ko [KERNEL.o]: DIR/all.o = the ISP module of build_ko.sh and a real sensor module as one object, so the
# emulator runs the sensor's own probe and stream calls through the exports of the ISP module; with the kernel's own objects
# (T10 / T20: V4L2 core) when the kit has them, then also DIR/ship.o = the module that ships with them
set -e
X=$(cat "$1/cross"); [ -s "$2" ] || { echo "link_sensor: INPUT MISSING: sensor module ${2:-(not given)}" >&2; exit 2; }
"${X}objcopy" --redefine-sym init_module=flow_sensor_init --redefine-sym cleanup_module=flow_sensor_exit --redefine-sym __this_module=sensor_this_module \
	--remove-section=.MIPS.abiflags --remove-section=.modinfo --remove-section=__versions "$2" "$1/sensor.o"
# the sensor may come from a build with another NaN flag: same ABI, no floating point in the kernel; ld wants equal flags
python3 -c 'import sys; a, b = (open(f, "rb").read() for f in sys.argv[1:]); open(sys.argv[2], "wb").write(b[:36] + a[36:40] + b[40:])' "$1/tx-isp.o" "$1/sensor.o"
# shellcheck disable=SC2086
"${X}ld" -r -o "$1/all.o" "$1/tx-isp.o" "$1/sensor.o" ${3:-}
[ -z "${3:-}" ] || [ ! -s "$1/tx-isp.ko" ] || "${X}ld" -r -o "$1/ship.o" "$1/tx-isp.ko" "$3"
