#!/bin/sh
# check_t32_fmt_fits_2542.sh [--mutate] [driver/t32]   (openimp #2542)
# T32 / T33: SET_FMT refuses a crop, scaler or front crop output larger than pix and changes nothing then; pix alone is
# scaled to pix; every start programs exactly the queued buffer's size, the direct start also the crop and front
# crop of the format (openimp #2455).  Real driver functions on the host.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t32_fmt_fits_2542
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t32}
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {	# $1 = hw.c, $2 = fs.c
	{ cat "$D"/tx_isp_t32*.h "$1" | grep -E '^#define[[:space:]]+T32_MSCA_[A-Z0-9_]+(\(ch\))?[[:space:]]+[^[:space:]]*[^\\]*$' | sort -u; fn "$D/tx_isp_t32_msca.h" 'static inline u32 t32_msca_size_word('
	  } > "$W/msca.inc"
	{ for p in 'static void t32_fs_fmt_attr(' 'int t32_fs_msca_attr(' 'static bool t32_fs_fmt_fits(' 'static int t32_fs_remote_event('; do fn "$2" "$p"; done
	  fn "$1" 'static bool t32_msca_buf_attr('
	  echo '#ifdef TX_ISP_T33'; fn "$1" 'static bool t33_msca_list_start('; echo '#else'; fn "$1" 'static bool t32_msca_live_start('; echo '#endif'
	  fn "$1" 'void t32_hw_msca_start('; } > "$W/body.inc"
	for v in "" -DTX_ISP_T33; do
		${CC:-cc} -O1 -w $v -I"$W" "$H/t32_fmt_fits_2542_host.c" -o "$W/h" || { echo "$n: host build failed $v"; return 2; }
		"$W/h" || return 1
	done
}
hw=$D/tx_isp_t32_hw.c; fs=$D/tx_isp_t32_fs.c
check "$hw" "$fs" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {	# $1 = hw or fs, $2 = sed
		t=$((t + 1)); cp "$hw" "$W/hw.c"; cp "$fs" "$W/fs.c"; sed -i "$2" "$W/$1.c"
		cmp -s "$hw" "$W/hw.c" && cmp -s "$fs" "$W/fs.c" && { echo "$n: mutant $t changes nothing: $2"; return; }
		check "$W/hw.c" "$W/fs.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $2"
	}
	m hw 's/^	if (a\[6\] == w && a\[7\] == h)$/	if (a[7] == h)/'
	m hw 's/^	if (a\[6\] == w && a\[7\] == h)$/	if (a[6] == w)/'
	m hw '/^static bool t32_msca_buf_attr/,/^}/s/^	memset(a, 0,.*/	return false;/'
	m hw '/^static bool t32_msca_buf_attr/,/^}/s/^	memset(a, 0,.*//'
	m hw '/^static bool t32_msca_buf_attr/,/^}/s/^	a\[0\] = 1;//'
	m hw '/^static bool t32_msca_buf_attr/,/^}/s/^	return w <= in_w.*/	return true;/'
	m hw 's/^	ch_wr(ch, T32_MSCA_CROP_SIZE, size);/	ch_wr(ch, T32_MSCA_CROP_SIZE, in_w << 16 | in_h);/'
	# the direct start, openimp #2455
	m hw 's/^	ch_wr(ch, T32_MSCA_CTRL, front_pos);/	ch_wr(ch, T32_MSCA_CTRL, 0);/'
	m hw 's/^	ch_wr(ch, T32_MSCA_CROP_POS, crop_pos);/	ch_wr(ch, T32_MSCA_CROP_POS, 0);/'
	m hw 's/^	ch_wr(ch, T32_MSCA_SCL_SIZE, t32_msca_size_word(out_w, out_h));/	ch_wr(ch, T32_MSCA_SCL_SIZE, size);/'
	m hw 's/^		in_w = a\[11\];/		;/'
	m hw 's/t32_msca_step(in_h, out_h)/t32_msca_step(in_h, h)/'
	m hw 's/^	curve_geom\[ch\].w = out_w;/	curve_geom[ch].w = w;/'
	m hw 's/^		front = a\[8\];/		;/'
	m fs 's/^		if (!t32_fs_fmt_fits(data))/		if (0)/'
	m fs 's/^	if (a\[6\] && a\[7\] && a\[6\] <= t32_g_rd32(f, 4) && /	if (a[6] \&\& a[7] \&\& /'
	m fs 's/ && a\[7\] <= t32_g_rd32(f, 8))$/)/'
	m fs 's/^	if (a\[6\] && a\[7\] && /	if (/'
	m fs 's/^	if (a\[6\] && a\[7\] && a\[6\] <= /	if (a[6] \&\& a[7] \&\& a[6] < /'
	m fs 's/^	a\[6\] = min(.*/	a[6] = min(a[6], a[1]);/'
	m fs 's/^	a\[7\] = min(.*//'
	m fs 's/^		a\[0\] = 1;/		a[0] = 1; a[8] = 1;/; s/^		a\[1\] = t32_g_rd32(f, 4);/		a[1] = in_w;/'
	m fs 's/^	if (!a\[8\] && !a\[0\] && !a\[3\] && /	if (!a[0] \&\& !a[3] \&\& /'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
