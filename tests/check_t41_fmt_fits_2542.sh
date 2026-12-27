#!/bin/sh
# check_t41_fmt_fits_2542.sh [--mutate] [driver/t41]   (openimp #2542)
# T41 SET_FMT refuses a format whose picture (crop, else scaler output, else front crop / sensor size) is larger than
# the buffer sized from pix, and changes nothing then; every other format is taken.  Real handlers on the host.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t41_fmt_fits_2542
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t41}/tx_isp_t41_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p&&!/^#line/{print} p&&/^}/{exit}' "$1"; }
check() {
	{ sed '/#include/d' "$H/../driver/include/tx_isp/tx_isp_frame_format.h"
	  for p in 'struct t41_msca_desc {' 'struct t41_msca_channel_attr {' 'struct t41_par_sensor_size {' \
		'struct t41_mscaler_input_size {'; do fn "$1" "$p"; done; } > "$W/types.inc"
	for p in 'int64_t tisp_channel_main_attr_set(uint32_t channel' 'static bool t41_msca_fmt_fits(' \
		'static bool t41_core_fmt_fits(' 'int frame_channel_vidioc_set_fmt(' \
		'int64_t ispcore_frame_channel_set_fmt('; do fn "$1" "$p"; done > "$W/body.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t41_fmt_fits_2542_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	"$W/h"
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {
		t=$((t + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $1"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $1"
	}
	m 's/^        if (!t41_core_fmt_fits(ch, /        if (0 \&\& !t41_core_fmt_fits(ch, /'
	m 's/^        !t41_msca_fmt_fits(&format->base, /        0 \&\& !t41_msca_fmt_fits(\&format->base, /'
	m 's/^    if (w && h && w <= f->pix.width && h <= max_h)/    if (w \&\& h \&\& h <= max_h)/'
	m 's/^    if (w && h && w <= f->pix.width && h <= max_h)/    if (w \&\& h \&\& w <= f->pix.width)/'
	m 's/^    if (w && h && w <= f->pix.width && h <= max_h)/    if (w <= f->pix.width \&\& h <= max_h)/'
	m 's/^    if (w && h && w <= f->pix.width && h <= max_h)/    if (w \&\& h \&\& w < f->pix.width \&\& h <= max_h)/'
	m 's/^    uint32_t max_h = f->pix.pixelformat < 2 ? ALIGN(f->pix.height, 16) : /    uint32_t max_h = /'
	m 's/^    uint32_t max_h = f->pix.pixelformat < 2 ?/    uint32_t max_h = 1 ?/'
	m 's/^        w = !cw || x + cw > w ? /        w = !cw ? /'
	m 's/^        h = !ch || y + ch > h ? /        h = !ch ? /'
	m 's/^        h = !ch || y + ch > h ? /        h = y + ch > h ? /'
	m 's/^    uint32_t w = f->fcrop_enable ? f->fcrop_width : sensor_w;/    uint32_t w = sensor_w;/'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
