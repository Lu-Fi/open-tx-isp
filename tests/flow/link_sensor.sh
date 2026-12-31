#!/bin/sh
# link_sensor.sh DIR SENSOR.ko: DIR/all.o = the ISP module of build_ko.sh and a real sensor module as one object, so the
# emulator runs the sensor's own probe and stream calls through the exports of the ISP module
set -e
X=$(cat "$1/cross"); [ -s "$2" ] || { echo "link_sensor: INPUT MISSING: sensor module ${2:-(not given)}" >&2; exit 2; }
"${X}objcopy" --redefine-sym init_module=flow_sensor_init --redefine-sym cleanup_module=flow_sensor_exit --redefine-sym __this_module=sensor_this_module \
	--remove-section=.MIPS.abiflags --remove-section=.modinfo --remove-section=__versions "$2" "$1/sensor.o"
# the sensor may come from a build with another NaN flag: same ABI, no floating point in the kernel; ld wants equal flags
python3 -c 'import sys; a, b = (open(f, "rb").read() for f in sys.argv[1:]); open(sys.argv[2], "wb").write(b[:36] + a[36:40] + b[40:])' "$1/tx-isp.o" "$1/sensor.o"
"${X}ld" -r -o "$1/all.o" "$1/tx-isp.o" "$1/sensor.o"
