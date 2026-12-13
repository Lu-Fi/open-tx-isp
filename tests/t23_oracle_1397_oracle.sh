#!/bin/sh
# t23_oracle_1397_oracle.sh: openimp #1397 / #1398 / #1399 in Unicorn (tools/ko_emu/t33_binoracle.py, spec
# t23_oracle_1397.spec): vendor tx-isp-t23.ko vs our tisp_dpc_s_par_cfg, tisp_dpc_d_m1_par_cfg, tisp_y_sp_uu_w_b_wei_cfg,
# tiziano_set_parameter_clm (register write order / values), tisp_lsc_lut_valid_judge, tiziano_bcsh_Toffset_RGBYUV,
# tisp_s_wb_mode (tisp_wb_attr / awb_moa) and tisp_channel_main_stop (mscaler byte +12).  Needs T23_OEM_KO, T23_CORE_O
# (tx_isp_t23_core.o of this tree, Kbuild flags + -fkeep-static-functions) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t23_oracle_1397_oracle: SKIP (T23_OEM_KO / T23_CORE_O / python3 unicorn+pyelftools missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
for s in t23_oracle_1397.spec; do
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/$s" --n "${N:-2000}" || { echo "t23_oracle_1397_oracle: FAIL ($s)"; exit 1; }
done
echo "t23_oracle_1397_oracle: ok"
