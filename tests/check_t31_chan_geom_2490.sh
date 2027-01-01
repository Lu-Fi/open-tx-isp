#!/bin/sh
# check_t31_chan_geom_2490.sh [--mutate] [driver/t31]   (Lu-Fi/openimp #2490)
# T31 SET_FORMAT: front crop, scaler and crop are measured like the vendor (sensor -> front crop -> scaler -> crop).
# The real SET_FORMAT arm and its helpers run on the host; the attribute words that reach tisp_channel_attr_set and
# the format that goes back to libimp are compared.  The old code measured both windows in the output picture.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
C=$d/tx_isp_core.c; G=$d/tx_isp_t31_chan_geom.h; t=$(dirname "$0")
[ -f "$C" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # core.c geom.h tag
	{
		awk '/^static void ispcore_disable_crop_rect\(/ {p = 1} /^static int ispcore_msca_out_fmt_from_pixelformat/ {exit}
			/^static void ispcore_frame_format_to_attr_words\(/ {p = 1} p {print}' "$1"
		echo 'static int set_format(struct tx_isp_dev *isp_dev, struct disp *dispatch, void *ev_data)'
		echo '{ int result = 0; switch (TX_ISP_FRAME_EVENT_SET_FORMAT) {'
		awk '/^        case TX_ISP_FRAME_EVENT_SET_FORMAT: \{/ {p = 1} /^        case TX_ISP_FRAME_EVENT_STREAM_ON: \{/ {exit} p {print}' "$1"
		echo '} return result; }'
	} > "$T/t31_chan_geom_cut.h"
	grep -q 'tisp_channel_attr_set(dispatch' "$T/t31_chan_geom_cut.h" || { echo "FAIL: SET_FORMAT arm not found"; return 3; }
	if [ -f "$2" ]; then cp "$2" "$T/tx_isp_t31_chan_geom_sel.h"; else echo '#include "tx_isp_t31_fcrop.h"' > "$T/tx_isp_t31_chan_geom_sel.h"; fi
	${HOSTCC:-gcc} -O1 -Wall -Wno-unused -I"$T" -I"$d" -o "$T/$3" "$t/t31_chan_geom_2490_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	"$T/$3"
}
run "$C" "$G" real || exit 1
[ $mut = 1 ] || exit 0
n=0; bad=0
m() { # file(c|g) sed-expression
	n=$((n + 1)); cp "$C" "$T/m.c"; cp "$G" "$T/m.h"
	if [ "$1" = c ]; then f=$T/m.c; o=$C; else f=$T/m.h; o=$G; fi
	sed -i "$2" "$f"
	cmp -s "$f" "$o" && { echo "mutant $n not applied: $2"; bad=1; return; }
	run "$T/m.c" "$T/m.h" "m$n" > "$T/out"; r=$?
	[ $r = 1 ] || { echo "mutant $n (rc $r) not killed: $2"; bad=1; }
}
m g 's/win\[3\] > w - win\[1\]/0/'
m g 's/win\[4\] > h - win\[2\]/0/'
m g 's/win\[1\] > w ||/0 ||/'
m g 's/&& !win\[1\] && !win\[2\]/\&\& !win[2]/'
m g 's/^\t\tin_w = fc\[3\];/\t\t;/'
m g 's/sc\[0\] ? sc\[1\] : in_w, sc/in_w, sc/'
m g 's/(pix_w != in_w || pix_h != in_h)/0/'
m g 's/if (out_w > pix_w ||/if (/'
m g 's/out_h > ((pix_h + 15) \& ~15U)/0/'
m g 's/((pix_h + 15) & ~15U)/pix_h/'
m g 's/if (fc\[0\] && sc\[0\]/if (0/'
m c 's/if (dispatch->channel_id != 0 && !t31_fcrop.en/if (0/'
m c 's/dispatch->channel_id != 0 && !t31_fcrop.en/!t31_fcrop.en/'
m c 's/dispatch->channel_id != 0 && !t31_fcrop.en/dispatch->channel_id != 0/'
m c 's/^                     tisp_fcrop_fits_channels(attr/                     0 \&\& tisp_fcrop_fits_channels(attr/'
m c 's/^                ispcore_attr_words_to_frame_format(format, attr_words);//'
m c 's/fmt->fcrop_left = a\[9\]/fmt->fcrop_left = a[10]/'
m c 's/(!t31_fcrop.en \&\& attr_words\[0\]/(0/'
[ $bad = 0 ] && echo "PASS $n mutants killed"
exit $bad
