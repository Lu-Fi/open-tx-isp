#!/bin/sh
# check_t21_split_helpers_539.sh [--mutate]   (openimp #539, #2250: T21 helpers split out of vendor functions)
#
# The readable T21 rewrites in driver/t21/tx_isp_t21_adr_oem.inc have named static helpers; the vendor ko has no such
# symbols because the same code sits inline in the vendor function:
#   t21_adr_knee_seg t21_adr_bell t21_adr_knee_row t21_adr_knee_row_rising
#                           Tiziano_adr_fpga (tx-isp-t21.ko 0x132e0) -> L_Tiziano_adr_fpga
#   t21_awb_interp1 t21_awb_interp2 t21_awb_knot t21_awb_mesh_at
#                           Tiziano_Awb_Ct_Detect (0x11474) -> L_Tiziano_Awb_Ct_Detect
#   t21_defog_rise t21_defog_fall
#                           Tiziano_defog_fpga (0x15bb0) -> L_Tiziano_defog_fpga
# Proof = the vendor proof of the parents with the helpers in their call path:
#   t21_adr_fpga_check.sh / t21_awb_ctdet_check.sh: host build of the parent + its helpers against the frozen vendor
#     results (tools/ko_emu/oracle_t21_adr_fpga.py / oracle_t21_awb_ctdet.py --freeze); with --mutate their mutant
#     lists include mutations inside every helper body (all must be reported);
#   tools/ko_emu/oracle_t21_adr_deep.py tiziano_defog_algorithm (vendor callee Tiziano_defog_fpga, ours runs
#     L_Tiziano_defog_fpga with t21_defog_rise as a real call and t21_defog_fall inline): 0 mismatches, and the
#     PROF profile of our object must show t21_defog_rise.  Needs T21_OEM_KO + T21_RECOVERED_O (tools/oracle_env.sh),
#     unicorn and the jxf23 tuning bin (T21_ADR_IQ_BIN, else external/ingenic-sdk/sensor-iq/t21/jxf23.bin with the
#     md5 of #1482); without them the defog part prints a SKIP line (the host parts still run).
N=check_t21_split_helpers_539
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
mode=; [ "${1:-}" = "--mutate" ] && mode=--mutate
need() { grep -qF -- "$1" "$SRC" || { echo "$N: FAIL (missing in tx_isp_t21_adr_oem.inc: $1)"; exit 1; }; }
need 'static int32_t t21_adr_knee_seg(int32_t y_hi, int32_t dy, int32_t dx, int32_t x_hi, int32_t x)'
need 'static int32_t t21_adr_bell(int32_t dist, int32_t denom, int32_t k)'
need 'static void t21_adr_knee_row(int32_t *row, const int32_t (*tab)[9], const int32_t *knot, int32_t ev)'
need 'static void t21_adr_knee_row_rising(int32_t *row, uint32_t first)'
need 'static uint32_t t21_awb_interp1(uint32_t q, uint32_t x, uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1)'
need 'static uint32_t t21_awb_interp2(uint32_t q, uint32_t x, uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1)'
need 'static uint32_t t21_awb_knot(const uint32_t *pos, uint32_t v, uint32_t q)'
need 'static uint32_t t21_awb_mesh_at(const struct t21_awb_mesh *m, const uint32_t *mesh, uint32_t ri, uint32_t bi,'
need 'static int32_t t21_defog_rise(const int32_t *x, const int32_t *y, int k, int32_t v, uint32_t *up)'
need 'static void t21_defog_fall(const int32_t *c, const int32_t *d, int k, int32_t v, int32_t *out, uint32_t *up)'
need '			s4 = k == 4 ? k2[4] : t21_defog_rise(k1, k2, k, y, &up);'
need '		t21_defog_fall(k3, k4, k, y, &fall_val, &up);'
for g in t21_adr_fpga_check.sh t21_awb_ctdet_check.sh; do
	out=$(sh "$H/$g" $mode 2>&1) || { echo "$N: FAIL ($g $mode)"; echo "$out" | tail -5; exit 1; }
	echo "$N: $(echo "$out" | tail -1)"
done
JXF23=$H/../external/ingenic-sdk/sensor-iq/t21/jxf23.bin
BIN=${T21_ADR_IQ_BIN:-}
if [ -z "$BIN" ] && [ -r "$JXF23" ]; then
	[ "$(md5sum < "$JXF23" | cut -c1-32)" = d5a7b0353bfa8eb9534d5c55616294da ] ||
		{ echo "$N: FAIL (submodule jxf23.bin md5 changed: re-measure with the new bin)"; exit 1; }
	BIN=$JXF23
fi
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "$BIN" ] ||
	! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: defog SKIP (T21_OEM_KO / T21_RECOVERED_O / jxf23.bin / unicorn missing; host parts ok)"
	exit 0
fi
r=$(PROF=40 python3 "$H/../tools/ko_emu/oracle_t21_adr_deep.py" "$T21_OEM_KO" "$T21_RECOVERED_O" tiziano_defog_algorithm \
	--n "${T21_SPLIT_N:-60}" --seed 539 --bin "$BIN" --show 0 2>&1)
line=$(echo "$r" | grep '^oracle_t21_adr_deep tiziano_defog_algorithm:' | tail -1)
case "$line" in *" cases, 0 mismatches;"*) ;; *) echo "$N: FAIL (defog oracle: ${line:-no result})"; echo "$r" | tail -3; exit 1;; esac
nc=$(echo "$line" | sed -n 's/^[^:]*: \([0-9]*\) cases,.*/\1/p')
[ "${nc:-0}" -gt 0 ] || { echo "$N: FAIL (defog oracle compared no case)"; exit 1; }
rise=$(echo "$r" | sed -n '/^profile O/,/^insns/p' | awk '$1 ~ /^t21_defog_rise([.]|$)/{print $2; exit}')
[ "${rise:-0}" -gt 0 ] || { echo "$N: FAIL (t21_defog_rise not run in the defog oracle)"; exit 1; }
echo "$N: defog ok ($(echo "$line" | cut -d';' -f1 | sed 's/^oracle_t21_adr_deep //'), t21_defog_rise $rise insns per case)"
echo "$N: ok"
