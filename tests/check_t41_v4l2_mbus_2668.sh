#!/bin/sh
# check_t41_v4l2_mbus_2668.sh [driver/t41] [--mutate]   (openimp #2668)
# T41 sensor bridge (7.x): the core must get the Bayer order and the depth of the sensor driver. Before, every sensor was
# RGGB 10 bit: red and blue were swapped on the BGGR sensors (sc5336). Runs tx_isp_t41_v4l2_mbus.h on the host against the
# decoder of the core and checks that the bridge uses it at every update.
d=${1:-$(dirname "$0")/../driver/t41}; t=$(cd "$(dirname "$0")" && pwd); n=check_t41_v4l2_mbus_2668
H=tx_isp_t41_v4l2_mbus.h; B=tx_isp_t41_v4l2_sensor.c
if [ "$2" = --mutate ]; then
	sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	mutant() { # file, sed expression
		m=$(mktemp -d); c=$((c + 1)); cp "$d/$H" "$d/$B" "$m/"
		sed -i "$2" "$m/$1"
		if cmp -s "$m/$1" "$d/$1"; then echo "$n: mutant does not apply: $1 $2"; rc=1
		elif sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $1 $2"; rc=1; fi
		rm -rf "$m"
	}
	mutant $B 's/video->mbus.code = bayer->vi_fmt;/video->mbus.code = 0x5207;/'
	mutant $B 's/sensor_csi_fmt = bayer->csi_fmt;/sensor_csi_fmt = 1;/'
	mutant $B 's/t41_v4l2_mbus_find(fmt->format.code)/t41_v4l2_mbus_find(MEDIA_BUS_FMT_SRGGB10_1X10)/'
	mutant $H 's/SBGGR10_1X10, 0x5204/SBGGR10_1X10, 0x5207/'
	mutant $H 's/SGBRG10_1X10, 0x5205/SGBRG10_1X10, 0x5206/'
	mutant $H 's/0x5208, 2/0x5208, 1/'
	mutant $H 's/	return NULL;/	return \&t41_v4l2_mbus_tab[7];/'
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
[ -f "$d/$H" ] || fail "the bridge has no Bayer formats ($H)"
o=$(mktemp); trap 'rm -f "$o"' EXIT
${HOSTCC:-cc} -Wall -Wextra -Werror -O1 -I"$d" -o "$o" "$t/v4l2_mbus_2668.c" || fail "host build"
"$o" || fail "Bayer order or depth"
u=$(awk '/^static int t41_v4l2_sensor_read_fmt\(/{on=1} on{print} on&&/^}/{exit}' "$d/$B")
for l in 'bayer = t41_v4l2_mbus_find(fmt->format.code);' 'video->mbus.code = bayer->vi_fmt;' 's->sensor.attr.bus.mipi.mipi_sc.sensor_csi_fmt = bayer->csi_fmt;'; do
	echo "$u" | grep -qF "$l" || fail "sensor_read_fmt: no '$l'"
done
awk '/^static int t41_v4l2_sensor_update\(/{on=1} on{print} on&&/^}/{exit}' "$d/$B" | grep -q '^	ret = t41_v4l2_sensor_read_fmt(s, &fmt);' ||
	fail "sensor_update does not read the format"
[ "$(grep -cE 'mbus\.code =|sensor_csi_fmt =' "$d/$B")" = 2 ] || fail "the format is set in a second place"
echo "$n: OK"
