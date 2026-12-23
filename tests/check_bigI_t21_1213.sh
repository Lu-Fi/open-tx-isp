#!/bin/sh
# check_bigI_t21_1213.sh [--mutate]   (openimp #539 batch I)
#
# Readable rewrites of T21 table functions (globals -> ISP registers), proven against tx-isp-t21.ko in Unicorn
# (tools/ko_emu/t33_binoracle.py with the bigI_t21_*.spec state sets; oracle_auto.py mutants died):
#   tisp_mdns_y_2d_param_cfg 0x1daf4, tisp_mdns_y_3d_param_cfg 0x1d220, tisp_mdns_c_3d_param_cfg 0x1eb7c,
#   tiziano_defog_params_init 0x25498.
# Source guard: the vendor-equal forms are present.  --mutate: a wrong register, shift, count or copy must fail.
# Oracle part (vendor == ours) with T21_OEM_KO + T21_RECOVERED_O (object of this tree, Kbuild flags) and
# python3 unicorn + pyelftools, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F21=$H/../driver/t21/tx_isp_t21_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() {  # $1 = file, $2 = fixed string
	grep -qF -- "$2" "$1" || { echo "check_bigI_t21_1213: missing in $(basename "$1"): $2"; return 1; }
}
run21() {
	need "$1" 'mdns_write_quads(0x1d04, mdns_y_cs_stren_intp, mdns_y_cs_npv_array, 16);' &&
	need "$1" 'mdns_write_quads(0x1d44, mdns_y_rm_stren_intp, mdns_y_rm_npv_array, 16);' &&
	need "$1" 'return bhold << 28 | sego << 24 | ewin << 16 | iwin << 8 | bwin;' &&
	need "$1" 'return wei << 24 | opt << 16 | wei << 8 | opt;' &&
	need "$1" 'system_reg_write(reg + 4, 400 << 16 | 300);' &&
	need "$1" 'system_reg_write(reg + 8, mdns_sad_slope(sad1 - sad2, thres) << 16 | ((sad0 - sad1) << 3) / 10);' &&
	need "$1" 'system_reg_write(reg + 12, ((sad3 << 3) / 110) << 16 | ((sad2 - sad3) << 3) / 100);' &&
	need "$1" 'mdns_write_pairs(0x1c90, mdns_y_pbt_stren_intp, mdns_y_pbt_npv_array, 32);' &&
	need "$1" 'mdns_write_pairs(0x1df0, mdns_c_pbt_stren_intp, mdns_c_pbt_npv_array, 32);' &&
	need "$1" 'defog_write_u16_pairs(0x1380, param_defog_cent5_w_dis_array, 31);' &&
	need "$1" 'defog_write_weightlut(0x1440, param_defog_weightlut22);' &&
	need "$1" 'system_reg_write(reg + 8, v[9] << 16 | v[4]);' &&
	need "$1" 'system_reg_write(reg + 8, v[10] << 16 | v[9] << 8 | v[8]);' &&
	need "$1" 'defog_copy_words(&defog_fpga_para[2], param_defog_soft_ct_par_array, 6);'
}
run21 "$F21" || exit 1
echo "check_bigI_t21_1213: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = t21|t23, $2 = name, $3 = sed script
		n=$((n + 1))
		sed "$3" "$F21" > "$W/m.c"; run21 "$W/m.c" > /dev/null && { echo "check_bigI_t21_1213: mutant '$2' survived"; m=1; }
	}
	mutant t21 quadreg 's/mdns_write_quads(0x1d04,/mdns_write_quads(0x1d08,/'
	mutant t21 winshift 's/iwin << 8 | bwin;/iwin << 4 | bwin;/'
	mutant t21 sadconst 's/400 << 16 | 300/300 << 16 | 400/'
	mutant t21 slope 's|((sad0 - sad1) << 3) / 10);|((sad0 - sad1) << 3) / 100);|'
	mutant t21 cent5 's/param_defog_cent5_w_dis_array, 31);/param_defog_cent5_w_dis_array, 30);/'
	mutant t21 soft 's/&defog_fpga_para\[2\]/\&defog_fpga_para[0]/'
	[ $m = 0 ] || exit 1
	echo "check_bigI_t21_1213: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_bigI_t21_1213: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
orc() {  # $1 = vendor ko, $2 = our object, $3.. = spec names
	k=$1; o=$2; shift 2
	for s in "$@"; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$k" "$o" "$H/bigI_$s.spec" --n "${N:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_bigI_t21_1213: oracle $s FAIL: $out"; return 1; }
	done
}
if [ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ]; then
	orc "$T21_OEM_KO" "$T21_RECOVERED_O" t21_mdns_y_2d t21_mdns_y_3d t21_mdns_c_3d t21_defog_init || exit 1
	echo "check_bigI_t21_1213: T21 oracle ok (vendor == ours)"
else echo "check_bigI_t21_1213: T21 oracle SKIP (T21_OEM_KO / T21_RECOVERED_O missing)"; fi
