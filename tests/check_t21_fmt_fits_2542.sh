#!/bin/sh
# check_t21_fmt_fits_2542.sh [--mutate] [driver/t21]   (openimp #2542)
# T21 SET_FORMAT refuses a format whose picture (crop, else scaler output, else sensor size) is larger than the buffer
# sized from pix, and changes nothing then; every other format is taken.  The real event case runs on the host.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t21_fmt_fits_2542
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t21}; f=$d/tx_isp_t21_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep -E '^#define[[:space:]]+T21_CHN_REG_' "$d/tx_isp_t21_views.h"; fn "$d/tx_isp_t21_views.h" 'struct t21_chan_attr_view {'
	  fn "$1" 'struct t21_chan_attr_view {'; fn "$1" 'struct t21_frame_format_view {'; } > "$W/types.inc"
	{ fn "$1" 'static bool t21_fmt_attr('; fn "$1" 'int32_t tisp_channel_attr_set(int32_t param68'; } > "$W/body.inc"
	awk '/^int32_t ispcore_pad_event_handle\(/&&!/;$/{f=1} f&&/^\tcase 0x3000002:/{p=1} f&&/^\tcase 0x3000003:/{exit} p{print}' "$1" > "$W/case.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t21_fmt_fits_2542_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	"$W/h"
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {
		t=$((t + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $1"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $1"
	}
	m 's/^	return attr\[6\] <= format->width.*/	return true;/'
	m 's/^	return attr\[6\] <= format->width && /	return /'
	m 's/^	return attr\[6\] <= format->width && .*/	return attr[6] <= format->width;/'
	m 's/^	return attr\[6\] <= /	return attr[6] < /'
	m 's/ && attr\[7\] <= (nv ? ALIGN(format->height, 16) : format->height);/ \&\& attr[7] <= format->height;/'
	m 's/<= (nv ? ALIGN(format->height, 16) : format->height);/<= ALIGN(format->height, 16);/'
	m 's/^	bool nv = format->pixelformat == 0x3132564e ||/	bool nv =/'
	m 's/^	return attr\[6\] <= format->width/	return attr[1] <= format->width/'
	m '/^static bool t21_fmt_attr/,/^}/s/format->scaler_width : sensor_width/sensor_width : sensor_width/'
	m '/^static bool t21_fmt_attr/,/^}/s/attr\[7\] = format->crop_height/attr[7] = format->height/'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
