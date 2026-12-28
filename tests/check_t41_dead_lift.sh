#!/bin/sh
# check_t41_dead_lift.sh [--mutate] [driver/t41]   (openimp #1415 #1414)
#
# Dead machine-lifted T41 functions removed under the de-lift removal gates
# (no caller in the default or all-options object, no indirect reference).
# This guard keeps them out: none of the names below may be defined or called
# in driver/t41/*.c / *.h (comments do not count).  With T41_RECOVERED_O and
# NM set, the symbols must not be in the built object either.
#  #1414: the OEM tuning cluster left after #1410: tx_isp_core_ops_s_ctrl and
#         the tx_isp_*_g_* / *_s_* isra helpers (no caller; /dev/isp-m0 runs
#         the typed handlers of isp_core_tunning_unlocked_ioctl).
#  #1415: the lifted vendor AWB colour-temperature chain behind
#         tisp_awb_long_alogrithm (the native AWB is the only path since
#         openimp #1362); ISPAWBInterpolation2 ignored stack args 4..6 there.
#  #1779: tisp_comn_param_array_get (stock 0x18708; only stock caller
#         tisp_code_tuning_ioctl is not ported; the lift wrote all headers to +0).
# --mutate: a revived definition or a new call must fail.
# Exit 0 = ok, 1 = violation.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
DEAD='tisp_awb_long_alogrithm tisp_awb_ct_detect Tiziano_Awb_Ct_Detect_GrayWorld
 Tiziano_Awb_Ct_Detect_GrayWorld_mode Tiziano_Awb_Ct_Cal ISPAWBInterpolation1
 ISPAWBInterpolation2 func_zone_ct_weight
 tx_isp_ae_expoinfo_g_attr_isra_55 tx_isp_ae_expoinfo_s_attr_isra_20 tx_isp_ae_g_at_list_isra_70
 tx_isp_ae_g_ev_list_isra_69 tx_isp_ae_g_explist_isra_63 tx_isp_ae_s_explist_isra_24
 tx_isp_ae_weight_g_attr_isra_58 tx_isp_ae_weight_s_attr_isra_21 tx_isp_af_weight_g_attr_isra_49
 tx_isp_af_weight_s_attr_isra_16 tx_isp_ai_g_ratio_table_isra_75 tx_isp_awb_attr_g_attr_isra_51
 tx_isp_awb_weight_g_attr_isra_50 tx_isp_awb_weight_s_attr_isra_17 tx_isp_core_ops_s_ctrl
 tx_isp_gamma_g_attr_isra_42 tx_isp_gamma_s_attr_isra_9 tx_isp_get_ae_algo_handle_isra_21
 tx_isp_module_ratio_g_attr_isra_60 tx_isp_module_ratio_s_attr_isra_10
 tx_isp_set_ae_algo_open_isra_23 tx_isp_set_default_bin_path_isra_16 tx_isp_switch_bin_isra_78
 tx_isp_tmo_g_curve_isra_72 tx_isp_tmo_s_curve_isra_34
 tisp_comn_param_array_get
 api_ae_set_hist_bin dfg_array_cmp tisp_adr_param_array_get tisp_ae_algo_deinit_internal tisp_ae_algo_handle
 tisp_ae_algo_init tisp_ae_api_get_faceae tisp_ae_face_get tisp_ae_get_bv tisp_ae_sepc_area tisp_ae_sort_H2L
 tisp_af_api_set_attr tisp_af_set_hardware_param tisp_awb_set_statis_localtion tisp_bcsh_api_get_hue
 tisp_blc_ae_write_dgain tisp_clm_ct_interp tisp_clm_itp tisp_defog_api_get_strength
 tisp_defog_api_set_strength tisp_defog_dn_params_refresh tisp_defog_get_data tisp_defog_interp_trans_k
 tisp_defog_interrupt_static tisp_defog_max_filter tisp_defog_param_array_get tisp_defog_pm_get_regsize
 tisp_defog_pm_resume tisp_defog_pm_suspend tisp_defog_update_trans_k tisp_defog_write_reg_para1
 tisp_defog_write_reg_para3 tisp_g_ae_bv tisp_g_module_control tisp_gsm_api_set tisp_lce_clr_ram_part_0
 tisp_msca_ch_curve_write tisp_s_module_control tisp_s_statis_config_attr tisp_tmo_interplate'
re=$(echo $DEAD | sed 's/ /|/g')
run() {  # $1 = driver dir
	if cat "$1"/*.c "$1"/*.h 2>/dev/null |
		sed -e 's#//.*##' -e 's#/\*.*\*/##g' |
		awk '/\/\*/ {c=1} !c {print} /\*\// {c=0}' |
		grep -qE "(^|[^A-Za-z0-9_])($re)([^A-Za-z0-9_]|$)"; then
		echo "check_t41_dead_lift: a removed dead lifted function is back:"
		cat "$1"/*.c "$1"/*.h 2>/dev/null | sed -e 's#//.*##' -e 's#/\*.*\*/##g' |
			awk '/\/\*/ {c=1} !c {print} /\*\// {c=0}' |
			grep -oE "(^|[^A-Za-z0-9_])($re)([^A-Za-z0-9_]|$)" | sort -u | head -5
		return 1
	fi
	if [ -n "${T41_RECOVERED_O:-}" ] && [ -f "$T41_RECOVERED_O" ]; then
		${NM:-nm} "$T41_RECOVERED_O" 2>/dev/null | grep -qE " ($re)(\.[a-z0-9.]+)?$" &&
			{ echo "check_t41_dead_lift: symbol in $T41_RECOVERED_O"; return 1; }
	fi
	return 0
}
run "$d" || exit 1
# openimp #1865: stock stores 0 to chx_shd_flags at every scaler start (0x63420) and never reads it; without "used" GCC
# drops the variable and the stores as soon as the last dead reader is removed
grep -q 'chx_shd_flags __attribute__((used))' "$d/tx_isp_t41_recovered.c" || { echo "check_t41_dead_lift: chx_shd_flags is not marked used (#1865)"; exit 1; }
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, stdin = sed script applied to tx_isp_t41_recovered.c
		n=$((n + 1)); rm -rf "$W/d"; mkdir "$W/d"; cp "$d"/*.h "$W/d/" 2>/dev/null
		sed -f /dev/stdin "$f" > "$W/d/tx_isp_t41_recovered.c"
		if run "$W/d" > /dev/null; then echo "check_t41_dead_lift: mutant '$1' survived"; m=1; fi
	}
	mutant revive <<'EOF'
/^int32_t tisp_long_again_update(void);$/a\
int64_t ISPAWBInterpolation2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) { return 0; }
EOF
	mutant call <<'EOF'
0,/^int64_t tisp_awb_process(uint32_t channel)$/s/^int64_t tisp_awb_process(uint32_t channel)$/extern int64_t tisp_awb_ct_detect(uintptr_t, uintptr_t, uint32_t);\nint64_t tisp_awb_process(uint32_t channel)/
EOF
	[ $m = 0 ] || exit 1
	echo "check_t41_dead_lift: ok ($n/$n mutants killed)"
	exit 0
fi
echo "check_t41_dead_lift: ok"
