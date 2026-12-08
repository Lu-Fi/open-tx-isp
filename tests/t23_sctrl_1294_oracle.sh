#!/bin/bash
# openimp #1294: T23 apical_isp_core_ops_s_ctrl image controls vs the vendor tx-isp-t23.ko.
# Static part (always): the lifted s_ctrl / g_ctrl goto graphs still carry vendor branch-likely
# instructions only as /* asm: */ comments, so they must stay unreachable: exactly the four isp-m0 call
# sites (both filtered by regtrace_isp_m0_is_image_control), and the readable front switch keeps the
# vendor YUV gate (mbus 0x2011) and the hue overflow return -1.
# Unicorn part (tools/ko_emu/diff_t23_sctrl_1294.py): needs T23_VFP_KO (vendor tx-isp-t23.ko) and
# T23_VFP_OBJ (driver/t23 unit object or module object), else SKIP.
HERE=$(cd "$(dirname "$0")" && pwd); C=$HERE/../driver/t23/tx_isp_t23_core.c
calls=$(grep -E 'apical_isp_core_ops_[sg]_ctrl\(0,' "$C" | wc -l)
yuv=$(grep -c 'regtrace_t23_source_sensor_mbus_code == 0x2011U' "$C")
hue=$(grep -A1 'isp_printf(2, "BCSH Hue Value set overflow!\\n");' "$C" | grep -c 'return -1;')
if [ "$calls" != 4 ] || [ "$yuv" != 4 ] || [ "$hue" != 1 ]; then
	echo "t23_sctrl_1294_oracle: FAIL static (call sites $calls/4, YUV gates $yuv/4, hue -1 $hue/1)"; exit 1
fi
KO=${T23_VFP_KO:-}; OBJ=${T23_VFP_OBJ:-$HERE/../driver/t23/tx-isp-t23.o}
if [ ! -r "$KO" ] || [ ! -r "$OBJ" ] || ! python3 -c 'import unicorn, elftools' 2>/dev/null; then
	echo "t23_sctrl_1294_oracle: static OK; Unicorn SKIP (T23_VFP_KO / T23_VFP_OBJ / unicorn missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
out=$(python3 "$HERE/../tools/ko_emu/diff_t23_sctrl_1294.py" "$KO" "$OBJ" 2>&1); rc=$?
echo "$out" | tail -3
[ $rc -eq 0 ] && echo "t23_sctrl_1294_oracle: OK" || echo "t23_sctrl_1294_oracle: FAIL"
exit $rc
