#!/bin/sh
# check_bigI_t30_1213.sh [--mutate]   (openimp #539 batch I, T30)
#
# T30 functions proven against tx-isp-t30.ko in Unicorn (tools/ko_emu/t33_binoracle.py, tests/bigI_t30_*.spec):
#   tx_isp_vic_probe 0x7d4                 readable C (view with the OEM 0x144 / 0x150 offsets of the snap completion/mutex)
#   cmos_fsm_process_interrupt 0x2523c     register 0x7c is read before 0x400a4 (OEM order; the lift read 0x400a4 first)
#   ldc_core_ops_init 0x13f0c, ldc_pad_event_handle 0x14a08, mscaler_frame_channel_streamoff.isra.0 0x1677c,
#   ncu_pad_event_handle 0x12f1c: GET/SET_FORMAT and STREAM_ON ported from the OEM (#1444, bigI_t30_ncu_fmt.spec),
#   the other events and apical_custom_initialization 0xfd70: readable C since 2026-12-22 (t30_tr1222_check), equal
#     (ldc_core_ops_init: the two parameter-file messages are the printk format, like the OEM)
# Source guard: the vendor-equal forms are present.  --mutate: a wrong state, a lost dump_vsd store, a wrong error
# code, swapped log arguments, the old register order or the "%s" LDC message must fail.  Oracle part with T30_OEM_KO + T30_CORE_O, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() {  # $1 = file, $2 = fixed string
	grep -qF -- "$2" "$1" || { echo "check_bigI_t30_1213: missing in $(basename "$1"): $2"; return 1; }
}
t30_dev() {  # $1 = spec: ERE of the documented deviations (STREAM_ON 0x3000003 error returns -22 / -12 for 0, undo after a refused source)
	r='return vendor 0 ours (4294967274|4294967284)$'
	case $1 in
	t30_ncu_fmt) echo "^MISMATCH ncu_pad_event_handle\\(.*, 0x3000003, .*\\): ($r|pointer arg [0-9]+ byte \\+0x18c vendor [0-9a-f]+ ours 00 )" ;;
	t30_ldc_pad) echo "^MISMATCH ldc_pad_event_handle\\(.*, 0x3000003, .*\\): ($r|pointer arg [0-9]+ byte \\+0x7 vendor 04 ours 03 )" ;;
	esac
}
run30() {
	need "$1" 'vsd = kmem_cache_alloc(kmalloc_caches[9], GFP_KERNEL | __GFP_ZERO);' &&
	need "$1" '			   desc->parentid, desc->unitid);' &&
	need "$1" '		return -12;' &&
	need "$1" '	vsd->base.vic.state = 1;' &&
	need "$1" '	*(void **)dump_vsd = vsd;' &&
	need "$1" '	BUILD_BUG_ON(offsetof(struct tx_isp_t30_vic_probe_view, snap_mlock) != 0x150);' &&
	need "$1" '		if (APICAL_READ_32(0x7c) & 1) {'  &&
	need "$1" 'printk("flags is error; LDC will use default parameter!\n");' &&
	need "$1" '	ncu->uv_offset = ncu->fmt.pix.width * ncu->fmt.pix.height;' &&
	need "$1" '		isp_printf(2, "Please setup link firstly!\n");' &&
	need "$1" '	if (ncu->ref_frame_addr) {' &&
	need "$1" '	/* OEM 0x12f40: the format and stream-on events need a typed pad (+5) too */'
}
run30 "$F30" || exit 1
echo "check_bigI_t30_1213: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1))
		sed "$2" "$F30" > "$W/m.c"; run30 "$W/m.c" > /dev/null && { echo "check_bigI_t30_1213: mutant '$1' survived"; m=1; }
	}
	mutant state 's/vsd->base.vic.state = 1;/vsd->base.vic.state = 2;/'
	mutant dumpvsd 's/^\t\*(void \*\*)dump_vsd = vsd;/\t;/'
	mutant enomem 's/^\t\treturn -12;/\t\treturn -11;/'
	mutant logargs 's/desc->parentid, desc->unitid);/desc->unitid, desc->parentid);/'
	mutant regorder 's/if (APICAL_READ_32(0x7c) \& 1) {/if (APICAL_READ_32(0x7c) \& 2) {/'
	mutant ncuuv 's/ncu->uv_offset = ncu->fmt.pix.width \* ncu->fmt.pix.height;/ncu->uv_offset = ncu->fmt.pix.width;/'
	mutant ncuref 's/^\tif (ncu->ref_frame_addr) {/\tif (0) {/'
	mutant ldcmsg 's/printk("flags is error; LDC/printk("%s", "flags is error; LDC/'
	[ $m = 0 ] || exit 1
	echo "check_bigI_t30_1213: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_bigI_t30_1213: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
if [ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_CORE_O:-}" ]; then
	for s in t30_vic_probe t30_cmos_irq t30_ldc_init t30_ldc_pad t30_msc_off t30_ncu_pad t30_ncu_fmt t30_custom_init t30_custom_init0; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/bigI_$s.spec" --n "${N:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' && { [ -z "$(t30_dev $s)" ] || { echo "check_bigI_t30_1213: oracle $s: the documented deviation is gone"; exit 1; }; continue; }
		# openimp #2063 (docs/BEYOND_VENDOR.md): only the listed stream-on error paths may differ, every mismatch is read
		[ -n "$(t30_dev $s)" ] || { echo "check_bigI_t30_1213: oracle $s FAIL: $out"; exit 1; }
		python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/bigI_$s.spec" --n "${N:-300}" --faultequal --max-fault-pct 50 --show 1000000 > "$W/dev" 2>&1
		all=$(grep -c '^MISMATCH' "$W/dev"); sum=$(sed -n 's/^t33_binoracle: .* cases, \([0-9]*\) mismatches$/\1/p' "$W/dev")
		new=$(grep '^MISMATCH' "$W/dev" | grep -vE "$(t30_dev $s)")
		[ "$all" = "$sum" ] && [ -z "$new" ] || { echo "check_bigI_t30_1213: oracle $s FAIL ($all of $sum read): $(echo "$new" | head -2)"; exit 1; }
		echo "check_bigI_t30_1213: $s: $sum documented deviations (#2063), nothing else"
	done
	echo "check_bigI_t30_1213: T30 oracle ok (vendor == ours)"
else echo "check_bigI_t30_1213: T30 oracle SKIP (T30_OEM_KO / T30_CORE_O missing)"; fi
