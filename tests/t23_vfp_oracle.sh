#!/bin/bash
# openimp #1173: the T23 vendor frame path (frame_path=1) lifts vs the vendor tx-isp-t23.ko in Unicorn
# (tools/ko_emu/t33_binoracle.py): frame_channel_unlocked_ioctl, open, release, __vb2_queue_free/cancel,
# __frame_channel_vb2_streamoff, __enqueue_in_driver, __fill_v4l2_buffer.  The hand state specs in
# t23_vfp_oracle/ hand each function a real channel record (file->private_data, vb2 records in bufs[], empty
# or one-entry queued/done lists), so the command bodies run instead of faulting on random pointers.
# Needs T23_VFP_KO (vendor tx-isp-t23.ko, md5 7695c89c...) and T23_VFP_OBJ (driver/t23/tx-isp-t23.o of a built module,
# or the unit object), else SKIP.  Own variable names: T23_OEM_KO / T23_OBJ belong to t23_awb_lum_oracle (another ko).  Mutants of the lifts (tools/ko_emu/oracle_auto.py --hand) must die; see the
# CHANGELOG entry for the last mutant run.
# zb1213_*.spec (openimp #1213): the T23 zero-base fixes (hv_flip_enable, AWB zone weight getter + g_attr, ispcore_sync_sensor_attr).
# zb1637_*.spec (openimp #1637): the AWB zone weight setter (s_attr.isra.68 + isp_tlib_api_s_awb_zone_weight, routed cid 0x8000010).
HERE=$(cd "$(dirname "$0")" && pwd); PY=$HERE/../tools/ko_emu/t33_binoracle.py
KO=${T23_VFP_KO:-}; OBJ=${T23_VFP_OBJ:-$HERE/../driver/t23/tx-isp-t23.o}
if [ ! -r "$KO" ] || [ ! -r "$OBJ" ] || ! python3 -c 'import unicorn, elftools' 2>/dev/null; then
	echo "t23_vfp_oracle: SKIP (T23_VFP_KO / T23_VFP_OBJ / unicorn missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
# guard (2026-12-13, fncache worker): a single unit object (e.g. tx_isp_t23_core.base.o of oracle_auto) lacks the globals
# of the other units ('global ivdc_vb_type missing') and failed every spec: the specs need the whole module object
if command -v python3 >/dev/null && ! python3 -c 'import sys; from elftools.elf.elffile import ELFFile; e = ELFFile(open(sys.argv[1], "rb")); s = e.get_section_by_name(".symtab"); sys.exit(0 if s and s.get_symbol_by_name("ivdc_vb_type") else 1)' "$OBJ" 2>/dev/null; then
	echo "t23_vfp_oracle: SKIP (T23_VFP_OBJ $OBJ is not the whole T23 module object: no ivdc_vb_type)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
fail=0
for s in "$HERE"/t23_vfp_oracle/*.spec; do
	out=$(python3 "$PY" "$KO" "$OBJ" "$s" --n 300 --faultequal --max-fault-pct 50 --max-insns 300000 2>&1); rc=$?
	if [ $rc -ne 0 ]; then
		echo "t23_vfp_oracle: FAIL $(basename "$s")"; echo "$out" | grep -v '^ ' | head -5; fail=1
	fi
done
[ $fail -eq 0 ] && echo "t23_vfp_oracle: OK ($(ls "$HERE"/t23_vfp_oracle/*.spec | wc -l) functions)"
exit $fail
