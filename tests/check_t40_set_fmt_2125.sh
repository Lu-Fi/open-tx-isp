#!/bin/sh
# check_t40_set_fmt_2125.sh [--mutate] [driver/t40]   (openimp #2125)
# T40 SET_FMT refuses a frame type != 1, a field other than 0 / 4 and a colorspace != 8 like stock 0xe404, before anything is programmed.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep -E '^#define REGTRACE_TISP_(BUF_TYPE_VIDEO_CAPTURE|FIELD_STOCK|FIELD_NONE|COLORSPACE_[A-Z0-9]+) ' "$1"
	  fn "$1" 'struct regtrace_tisp_pix_format {'; fn "$1" 'struct regtrace_frame_image_format {'
	  fn "$1" 'static void regtrace_normalize_frame_format('; fn "$1" 'static long regtrace_framechan_check_format('; } > "$W/b.inc"
	${CC:-cc} -O1 -w -DBODY_INC="\"$W/b.inc\"" "$H/t40_set_fmt_2125_host.c" -o "$W/h" || { echo "check_t40_set_fmt_2125: host build failed"; return 2; }
	"$W/h" || return 1
	fn "$1" 'static long regtrace_framechan_format_ioctl(' > "$W/i"
	a=$(grep -n 'regtrace_framechan_check_format(&format)' "$W/i" | cut -d: -f1); b=$(grep -n 'regtrace_framechan_formats\[channel\] = format' "$W/i" | cut -d: -f1)
	[ -n "$a" ] && [ -n "$b" ] && [ "$a" -lt "$b" ] && sed -n "$((a + 1)),$((a + 2))p" "$W/i" | tr -d ' \n' | grep -q 'if(ret)returnret;' ||
		{ echo "check_t40_set_fmt_2125: SET_FMT does not check the format first"; return 1; }
}
v=${f%recovered.c}v4l2.c
grep -q '^	format.pix.field = 4;' "$v" && grep -q '^	format.pix.colorspace = 8;' "$v" || { echo "check_t40_set_fmt_2125: the V4L2 bridge sends a format that SET_FMT refuses"; exit 1; }
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {
		n=$((n + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "check_t40_set_fmt_2125: mutant $n changes nothing"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_set_fmt_2125: mutant $n survived: $1"
	}
	m 's/^    if (format->type != REGTRACE_TISP_BUF_TYPE_VIDEO_CAPTURE) {/    if (0) {/'
	m 's/} else if (format->pix.field && format->pix.field != REGTRACE_TISP_FIELD_STOCK) {/} else if (format->pix.field != REGTRACE_TISP_FIELD_STOCK) {/'
	m 's/} else if (format->pix.field && format->pix.field != REGTRACE_TISP_FIELD_STOCK) {/} else if (0) {/'
	m 's/} else if (format->pix.colorspace != REGTRACE_TISP_COLORSPACE_STOCK) {/} else if (0) {/'
	m 's/^    format->pix.field = REGTRACE_TISP_FIELD_STOCK;/    format->pix.field = REGTRACE_TISP_FIELD_NONE;/'
	m '/^        ret = regtrace_framechan_check_format(&format);/d'
	[ $k = $n ] || exit 1
	echo "check_t40_set_fmt_2125: $k/$n mutants killed"
fi
echo "check_t40_set_fmt_2125: ok"
