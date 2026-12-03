#!/bin/sh
# openimp #1136 guard: the live T23 AWB runtime (regtrace_t23_awb_hlil_calculate) runs the vendor CT prior: the
# JZ_Isp_Awb table step once per frame (tx_isp_awb_prior_t23 into _awb_ct_th_inter / _awb_ct_wgt_inter) and the
# per-zone Tiziano_Awb_Ct_Detect weight (tx_isp_awb_prior_t23_zone) on the main and the cluster mesh weights; the
# loader reads the CT tables at bin offsets 0x11f8 / 0x1228 (regtrace_t23_awb_ct_load).  --mutate: each removed piece must be detected.
# Bit-exactness vs tx-isp-t23.ko: tests/awb_ext_host.sh (tools/ko_emu/oracle_t23_awb_ctdet.py).
D=${1:-../driver/t23}; [ "$1" = --mutate ] && { MUT=1; D=${2:-../driver/t23}; }
chk() {  # $1 = driver/t23 dir
	R=$1/tx_isp_t23_awb_runtime.inc; C=$1/tx_isp_t23_core.c
	[ "$(grep -c 'regtrace_t23_awb_ct_prior_frame();' "$R")" = 1 ] || { echo "no per-frame table step"; return 1; }
	grep -q 'zw\[i\] = regtrace_t23_awb_ct_prior_w(r, b, regtrace_t23_awb_hlil_mesh_q(mesh, r, b));' "$R" \
		|| { echo "cluster weights without the CT prior"; return 1; }
	grep -q 'regtrace_t23_awb_hlil_mesh_weight\[i\] = regtrace_t23_awb_ct_prior_w(rg_q, bg_q,' "$R" \
		|| { echo "zone weights without the CT prior"; return 1; }
	grep -q 'tx_isp_awb_prior_t23_zone(REGTRACE_T23_AWB_HLIL_POINT_POSITION' "$R" || { echo "zone leaf not called"; return 1; }
	T=$1/tx_isp_t23_awb_runtime_tuning.inc
	grep -q '#define REGTRACE_T23_AWB_CT_TH_OFFSET   0x11f8U' "$T" && grep -q '#define REGTRACE_T23_AWB_CT_PARA_OFFSET 0x1228U' "$T" && \
	grep -q 'regtrace_t23_awb_hlil_distance_parameters); ret = regtrace_t23_awb_ct_load(); if (ret) return ret;' "$C" \
		|| { echo "CT tables not loaded"; return 1; }
}
chk "$D" || { echo "t23_awb_ct_prior_1136_check: FAIL"; exit 1; }
if [ -n "$MUT" ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
	for m in 's/^    regtrace_t23_awb_ct_prior_frame();.*//' 's/zw\[i\] = regtrace_t23_awb_ct_prior_w(r, b, /zw[i] = (/' \
		's/mesh_weight\[i\] = regtrace_t23_awb_ct_prior_w(rg_q, bg_q,/mesh_weight[i] = (/'; do
		mkdir -p "$W/d" && cp "$D/tx_isp_t23_awb_runtime.inc" "$D/tx_isp_t23_core.c" "$D/tx_isp_t23_awb_runtime_tuning.inc" "$W/d/"
		sed -i "$m" "$W/d/tx_isp_t23_awb_runtime.inc"
		chk "$W/d" >/dev/null && { echo "t23_awb_ct_prior_1136_check: FAIL (mutation $m not detected)"; exit 1; }
	done
	cp "$D/tx_isp_t23_awb_runtime.inc" "$D/tx_isp_t23_core.c" "$D/tx_isp_t23_awb_runtime_tuning.inc" "$W/d/"; sed -i 's/0x1228U/0x1230U/' "$W/d/tx_isp_t23_awb_runtime_tuning.inc"
	chk "$W/d" >/dev/null && { echo "t23_awb_ct_prior_1136_check: FAIL (offset mutation not detected)"; exit 1; }
fi
echo "t23_awb_ct_prior_1136_check: PASS"
