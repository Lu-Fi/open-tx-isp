#!/bin/bash
# T31 AWB frame chain (openimp #1125): our JZ_Isp_Awb / Tiziano_awb_fpga / Ct_Detect / set_gain (driver/t31/tx_isp_tuning.c,
# built for mipsel with the exact Kbuild flags) vs the stock tx-isp-t31.ko in Unicorn (tools/ko_emu/diff_t31_awb_fpga.py):
# WB gain and AWB threshold writes, _awb_ct and the _awb_mf_para ramp, frame by frame, on every tuning bin.
# Always: static check that the stock history / ramp structure is in place (and that a mutation of it is caught).
# Oracle part needs T31_OEM_KO (vendor module), T31_TUNING_BINS (dir with T31 sensor bins), T31_KCC (a file defining
# KDIR, HOSTBIN and CC = the tx_isp_tuning.o compile command of a T31 kernel build, @WT@ / @BASE@ placeholders, as
# deepcode/soc/t31.cc) and python3 unicorn + pyelftools, else SKIP (error with T40_ORACLE_STRICT=1).
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$HERE/..; SRC=$ROOT/driver/t31/tx_isp_tuning.c
static_check() {  # $1 = source: the stock tail markers must all be there
	local f=$1 m
	for m in 'mf_words\[4\] = (u32)((s32)(live_gr - old_tr) / (s32)len + (s32)old_ar);' \
	         'hold = _awb_cluster_tail\[5\] ? _awb_cluster_tail\[6\] : _awb_cof\[1\];' \
	         'for (w = 16 - len, i = 15 - len; i < 15; i++, w++) {' \
	         'if (g == 0 || pix <= _pixel_cnt_th) {' \
	         'old_tr == old_ar && old_tb == old_ab) {'; do
		grep -q "$m" "$f" || { echo "missing: $m"; return 1; }
	done
}
static_check "$SRC" || { echo "t31_awb_fpga_oracle: FAIL (static: stock AWB tail not in tx_isp_tuning.c)"; exit 1; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
sed 's/if (g == 0 || pix <= _pixel_cnt_th) {/if (g == 0 || pix < _pixel_cnt_th) {/' "$SRC" > "$W/m.c"
static_check "$W/m.c" >/dev/null && { echo "t31_awb_fpga_oracle: FAIL (static mutation not detected)"; exit 1; }
KO=${T31_OEM_KO:-}; BD=${T31_TUNING_BINS:-}; KCC=${T31_KCC:-}
if [ ! -r "$KO" ] || [ ! -d "$BD" ] || [ ! -r "$KCC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t31_awb_fpga_oracle: SKIP (T31_OEM_KO / T31_TUNING_BINS / T31_KCC / python3 unicorn+pyelftools missing; static checks ok)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
. "$KCC"
# #1638: name the vendor module the run used (the tool places the bin day block relative to its tparams symbol)
echo "t31_awb_fpga_oracle: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
build() {  # $1 = worktree root, $2 = out .o (tx_isp_tuning.o, linked -r with the AWB study hook unit when present, #1133)
	local cc cg; cc=${CC//@WT@/$1}; cc=${cc//@BASE@/tx_isp_tuning}
	( cd "$KDIR" && PATH=$HOSTBIN:$PATH eval "$cc -ffunction-sections -w -c -o $2 $1/driver/t31/tx_isp_tuning.c" ) > "$2.log" 2>&1 || return 1
	[ -f "$1/driver/t31/tx_isp_t31_awb_gwfb.c" ] || return 0
	cg=${CC//@WT@/$1}; cg=${cg//@BASE@/tx_isp_t31_awb_gwfb}
	( cd "$KDIR" && PATH=$HOSTBIN:$PATH eval "$cg -ffunction-sections -w -c -o $2.gw.o $1/driver/t31/tx_isp_t31_awb_gwfb.c" \
		&& $HOSTBIN/mipsel-linux-ld -r -o $2.all.o $2 $2.gw.o && mv $2.all.o $2 ) >> "$2.log" 2>&1
}
build "$ROOT" "$W/ok.o" || { tail -5 "$W/ok.o.log"; echo "t31_awb_fpga_oracle: FAIL build"; exit 1; }
python3 "$ROOT/tools/ko_emu/diff_t31_awb_fpga.py" "$KO" "$W/ok.o" "$BD"/*.bin --n ${N:-24} --frames 16 > "$W/o.txt" \
	|| { head -12 "$W/o.txt"; tail -2 "$W/o.txt"; echo "t31_awb_fpga_oracle: FAIL"; exit 1; }
tail -1 "$W/o.txt"
# mutation: a ramp step over the full length instead of the remaining steps must be caught by the oracle
mkdir -p "$W/m/driver/t31"; cp -a "$ROOT/driver/t31/." "$W/m/driver/t31/"; ln -s "$ROOT/driver/include" "$W/m/driver/include"
[ -d "$ROOT/driver/common" ] && ln -s "$ROOT/driver/common" "$W/m/driver/common"
sed -i 's/(s32)(len - old_step) + (s32)old_ar);/(s32)len + (s32)old_ar);/' "$W/m/driver/t31/tx_isp_tuning.c"
grep -q '(s32)(len - old_step) + (s32)old_ar);' "$W/m/driver/t31/tx_isp_tuning.c" && { echo "t31_awb_fpga_oracle: FAIL (mutation did not apply)"; exit 1; }
build "$W/m" "$W/m.o" || { echo "t31_awb_fpga_oracle: FAIL mutation build"; exit 1; }
python3 "$ROOT/tools/ko_emu/diff_t31_awb_fpga.py" "$KO" "$W/m.o" "$(ls "$BD"/*.bin | head -1)" --n 12 --frames 16 > /dev/null \
	&& { echo "t31_awb_fpga_oracle: FAIL (ramp mutation not detected)"; exit 1; }
# openimp #2018 mutations: algorithm 1 without the global CT-detect mesh; a flag that survives a bank load.
# openimp #2028 (B5-02): a frame without pixels that runs on instead of leaving through the fail outputs.
for m in 's/^\t\tif (awb_algo_mode == 1)$/\t\tif (awb_algo_mode == 7)/' \
         's/^#define awb_algo_mode (\*(uint32_t \*)(_light_src + 0x4c))$/static uint32_t awb_algo_mode;/' \
         '/flat mesh of algorithm 1) \*\/$/,/goto fail_output;/s/goto fail_output;/break;/'; do
	cp "$ROOT/driver/t31/tx_isp_tuning.c" "$W/m/driver/t31/tx_isp_tuning.c"; sed -i "$m" "$W/m/driver/t31/tx_isp_tuning.c"
	cmp -s "$ROOT/driver/t31/tx_isp_tuning.c" "$W/m/driver/t31/tx_isp_tuning.c" && { echo "t31_awb_fpga_oracle: FAIL (mutation did not apply: $m)"; exit 1; }
	build "$W/m" "$W/m.o" || { echo "t31_awb_fpga_oracle: FAIL mutation build: $m"; exit 1; }
	python3 "$ROOT/tools/ko_emu/diff_t31_awb_fpga.py" "$KO" "$W/m.o" "$BD"/*.bin --n ${N:-24} --frames 16 > /dev/null \
		&& { echo "t31_awb_fpga_oracle: FAIL (mutation not detected: $m)"; exit 1; }
done
# openimp #2028 (B5-01): cluster mode is frame-local: equal to the stock with its scratch arrays cleared before every frame;
# a histogram that survives the frame must be caught.
clu() { python3 "$ROOT/tools/ko_emu/diff_t31_awb_fpga.py" "$KO" "$1" "$(ls "$BD"/*.bin | head -1)" --n 9 --frames 6 --cluster 1; }
clu "$W/ok.o" > "$W/o.txt" || { head -4 "$W/o.txt"; echo "t31_awb_fpga_oracle: FAIL cluster mode"; exit 1; }
sed '/^\tmemset(Cluster_rgbg_index_num, 0, sizeof(Cluster_rgbg_index_num));$/d' "$ROOT/driver/t31/tx_isp_tuning.c" > "$W/m/driver/t31/tx_isp_tuning.c"
cmp -s "$ROOT/driver/t31/tx_isp_tuning.c" "$W/m/driver/t31/tx_isp_tuning.c" && { echo "t31_awb_fpga_oracle: FAIL (cluster mutation did not apply)"; exit 1; }
build "$W/m" "$W/m.o" || { echo "t31_awb_fpga_oracle: FAIL cluster mutation build"; exit 1; }
clu "$W/m.o" > /dev/null && { echo "t31_awb_fpga_oracle: FAIL (cluster mutation not detected)"; exit 1; }
echo "t31_awb_fpga_oracle: ok (stock == ours on all bins, 5 mutations detected)"
