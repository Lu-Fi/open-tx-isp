#!/bin/sh
# check_t40_fmt_fits_2541.sh [--mutate] [driver/t40]   (openimp #2541)
# T40 SET_FMT refuses a format whose picture (crop, else scaler output, else source) is larger than the buffer sized
# from pix, and changes nothing then.  The real SET_FMT handler and its geometry helpers run on the host.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t40_fmt_fits_2541
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep -E '^#define REGTRACE_TISP_(BUF_TYPE_VIDEO_CAPTURE|FIELD_[A-Z]+|COLORSPACE_[A-Z0-9]+|VIDIOC_SET_FRAME_FORMAT) ' "$1"
	  for p in 'struct regtrace_tisp_pix_format {' 'struct regtrace_frame_image_format {'; do fn "$1" "$p"; done; } > "$W/types.inc"
	for p in 'static void regtrace_normalize_frame_format(' 'static long regtrace_framechan_check_format(' \
		'static bool regtrace_t40_msca_crop_on(' 'static void regtrace_t40_msca_target(' 'struct t40_msca_geometry {' \
		'static int regtrace_t40_msca_geometry(' 'static bool regtrace_t40_msca_fits(' \
		'static long regtrace_framechan_format_ioctl('; do fn "$1" "$p"; done > "$W/body.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t40_fmt_fits_2541_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	"$W/h"
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {
		t=$((t + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $1"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $1"
	}
	m 's/^            !regtrace_t40_msca_fits(&format, &geometry)) {/            0) {/'
	m 's/^        if (!regtrace_t40_msca_geometry(channel, &format, &geometry) &&/        if (regtrace_t40_msca_geometry(channel, \&format, \&geometry) ||/'
	m 's/^    return g->crop_width <= format->pix.width &&/    return/'
	m 's/^    return g->crop_width <= format->pix.width &&/    return g->crop_width < format->pix.width \&\&/'
	m 's/^           g->crop_height <= ALIGN(format->pix.height, 16);/           1;/'
	m 's/^           g->crop_height <= ALIGN(format->pix.height, 16);/           g->crop_height <= format->pix.height;/'
	m 's/^           g->crop_height <= ALIGN(format->pix.height, 16);/           g->crop_height <= ALIGN(format->pix.height + 1, 16);/'
	m 's/^        g->crop_width = g->target_width;/        g->crop_width = 0;/'
	m 's/^        g->source_width = format->fcrop_width;//'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
