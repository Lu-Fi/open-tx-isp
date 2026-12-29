#!/bin/sh
# check_t21_rev1224.sh [--mutate]   (T21 driver review 2026-12-24: openimp #1971, #1974, #1975, #1979)
# Vendor tx-isp-t21.ko against our object in Unicorn:
#  - tisp_sdns_param_array_set, every id (tests/t21pa_sdns.spec): id 0xce refreshes with the SDNS gain key (#1974)
#  - tisp_clm_param_array_get, every id (tests/t21pa_clm.spec): id 0x153 copies the shift word itself (#1975)
#  - tisp_s_wb_mode, every mode and wrong ones (tests/t21pa_wbmode.spec): a mode of 10 and up returns 0 and sets
#    awb_moa like stock (#1203)
#  - isp_core_tunning_unlocked_ioctl (tools/ko_emu/oracle_t21_tun_ioctl.py): no id is answered without the
#    dispatcher, -515 is 0, only a get copies back (#1971); ours only: sensor fps word with denominator 0 is
#    refused (#1979, beyond vendor)
# Source guards (always): no tuning static is addressed as another symbol + offset; a scalar is not a copy source.
# --mutate: every source mutation is BUILT (tests/t21_rev1224_obj.sh, T21_KBUILD_CMD) and must make its oracle
# report mismatches.
# Inputs: T21_OEM_KO, T21_RECOVERED_O, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP.
N=check_t21_rev1224
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); F=$R/driver/t21/tx_isp_t21_recovered.c
BO=$R/tools/ko_emu/t33_binoracle.py; TO=$R/tools/ko_emu/oracle_t21_tun_ioctl.py
if grep -nE '\(char \*\)&[A-Za-z_0-9]+ \+ 0x[0-9a-f]+\)\) \+ 0x200\)|&_scene_roui_weight \+ 0x' "$F"; then
	echo "$N: FAILED (a gain key is read through another symbol + offset)"; exit 1; fi
grep -qF '        src = &tiziano_clm_lut_shift;' "$F" || { echo "$N: FAILED (clm id 0x153 does not copy from &tiziano_clm_lut_shift)"; exit 1; }
if grep -n 'buf\[1\] == 0x08000030' "$F"; then echo "$N: FAILED (tuning ioctl answers the AE zone id itself)"; exit 1; fi
echo "$N: source ok"
KO=${T21_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_O / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
tab() {	# tab <spec> <object> <cases>: 0 = equal, 1 = mismatches, 2 = did not run
	python3 "$BO" "$KO" "$2" "$H/t21pa_$1.spec" --n "$3" > "$W/t.$$" 2>&1; out=$(tail -1 "$W/t.$$")
	case "$out" in *" 0 mismatches") return 0 ;; *" mismatches") return 1 ;; *) return 2 ;; esac
}
for s in sdns clm wbmode; do
	tab $s "$T21_RECOVERED_O" "${N_T21:-600}" || { echo "$N: FAILED (oracle $s: $out)"; exit 1; }
	echo "$N: $s ok ($out)"
done
python3 "$TO" "$KO" "$T21_RECOVERED_NOINL_O" > "$W/o.log" 2>&1 || { tail -6 "$W/o.log" | cut -c1-600; echo "$N: FAILED (tuning ioctl oracle)"; exit 1; }
tail -2 "$W/o.log"
[ "$(grep -c ': 0 mismatches in [1-9]' "$W/o.log")" = 2 ] || { echo "$N: FAILED (tuning ioctl oracle did not run)"; exit 1; }
echo "$N: ok (vendor == ours)"
[ $mut = 1 ] || exit 0
B=$H/t21_rev1224_obj.sh
sh "$B" "$R" "$W/probe.o" > "$W/probe.log" 2>&1; brc=$?
if [ $brc = 3 ]; then
	echo "$N --mutate: SKIP (no T21 compile recipe: T21_KCC / T31_KCC / T21_KBUILD_CMD)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
[ $brc = 0 ] || { tail -3 "$W/probe.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
k=0; n=0; j=0; J=${HO_JOBS:-4}
mutant1() {	# <kind: sdns|clm|wbmode|tun|fps> <label> <file below driver/t21> <sed script>
	M=$W/j$n/m; mkdir -p "$M/driver/t21"
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/driver/"; done
	cp -a "$R/driver/t21/." "$M/driver/t21/"
	sed -i "$4" "$M/driver/t21/$3"
	if cmp -s "$M/driver/t21/$3" "$R/driver/t21/$3"; then echo "$N: mutation $2 did not change $3"; return; fi
	case $1 in sdns | clm | wbmode) fl= ;; *) fl=--noinline ;; esac
	sh "$B" $fl "$M" "$M.o" > "$M.log" 2>&1 || { echo "$N: mutation $2 does not build"; tail -3 "$M.log"; return; }
	case $1 in
	sdns | clm | wbmode)
		python3 "$BO" "$KO" "$M.o" "$H/t21pa_$1.spec" --n 300 > "$M.out" 2>&1; out=$(tail -1 "$M.out")
		case "$out" in *" 0 mismatches") ;; *[1-9]*" mismatches") echo "$N: mutation $2 killed ($out)"; return ;; esac ;;
	tun | fps)
		python3 "$TO" "$KO" "$M.o" --n 1500 > "$M.out" 2>&1; rc=$?
		[ $1 = tun ] && pat='isp_core_tunning_unlocked_ioctl: [1-9][0-9]* mismatches' || pat='fps_den_guard: [1-9][0-9]* mismatches'
		if [ $rc = 1 ] && grep -q "$pat" "$M.out"; then echo "$N: mutation $2 killed ($(grep -o "$pat.*" "$M.out"))"; return; fi ;;
	esac
	echo "$N: mutation $2 survived or broke the oracle"; tail -3 "$M.out" | cut -c1-300
}
mutant() { n=$((n + 1)); ( mutant1 "$@" ) > "$W/r.$n" 2>&1 & j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }; }
U=tx_isp_t21_recovered.c
mutant sdns sdns_key_other_block $U 's/\t\ttisp_sdns_all_reg_refresh(sdns_gain_old + T21_GAIN_KEY_BUMP);/\t\ttisp_sdns_all_reg_refresh(dpc_gain_old + T21_GAIN_KEY_BUMP);/'
mutant sdns sdns_key_no_bump $U 's/\t\ttisp_sdns_all_reg_refresh(sdns_gain_old + T21_GAIN_KEY_BUMP);/\t\ttisp_sdns_all_reg_refresh(sdns_gain_old);/'
mutant sdns sdns_key_roi_weight $U 's/\t\ttisp_sdns_all_reg_refresh(sdns_gain_old + T21_GAIN_KEY_BUMP);/\t\ttisp_sdns_all_reg_refresh(*(int32_t *)((char *)_scene_roui_weight + 0xb8) + 0x200);/'
mutant sdns sdns_last_size $U 's/\t\tmemcpy(&sdns_c_flu_npv_array, (void \*)src, 64);/\t\tmemcpy(\&sdns_c_flu_npv_array, (void *)src, 60);/'
mutant clm clm_shift_source $U 's/        src = &tiziano_clm_lut_shift;/        src = tiziano_clm_h_lut;/'
mutant clm clm_shift_len $U '/        src = &tiziano_clm_lut_shift;/{n;s/len = 4;/len = 8;/}'
WB='/^int32_t tisp_s_wb_mode(int32_t mode, int32_t val1, int32_t val2)$/,/^}/'
mutant wbmode wb_wrong_mode_einval $U "${WB}s/^\tgoto out;/\treturn -EINVAL;/"
mutant wbmode wb_wrong_mode_stored $U "${WB}{s/^    if ((u32)mode >= 10) {/    if ((u32)mode >= 11) {/}"
mutant wbmode wb_moa_not_set $U "${WB}s/^    awb_moa = 1;/    awb_moa = 0;/"
S='/^static long isp_core_tunning_unlocked_ioctl(struct file \*file, unsigned int cmd,$/,/^}/'
mutant tun zone_answered_here $U "${S}s/\t\tif (buf\[0\]) {/\t\tif (buf[0] \&\& buf[1] == 0x08000030) {\n\t\t\tret = 0;\n\t\t} else if (buf[0]) {/"
mutant tun restart_code_kept $U "${S}s/\tif (ret == -515)/\tif (ret == -516)/"
mutant tun set_copies_back $U "${S}s/\t\t\tret = apical_isp_core_ops_s_ctrl(ops, &buf\[1\], 0);/\t\t\tret = apical_isp_core_ops_s_ctrl(ops, \&buf[1], 0);\n\t\t\tif (ret == 0 \&\& private_copy_to_user((void __user *)arg, buf, 12)) ret = -14;/"
mutant tun get_copy_len $U "${S}s/\t\t\t    private_copy_to_user((void __user \*)arg, buf, 12))/\t\t\t    private_copy_to_user((void __user *)arg, buf, 8))/"
mutant tun get_error_copied $U "${S}s/\t\t\tif ((ret == 0 || ret == -515) \&\&/\t\t\tif ((ret <= 0) \&\&/"
mutant fps fps_guard_off tx_isp_t21_tuning_ctl.h 's/\t\tif ((v \& 0xffff) == 0) {/\t\tif (0) {/'
mutant fps fps_guard_numerator tx_isp_t21_tuning_ctl.h 's/\t\tif ((v \& 0xffff) == 0) {/\t\tif ((v >> 16) == 0) {/'
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i" && k=$((k + 1)); done
[ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
