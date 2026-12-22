#!/bin/sh
# t30_tr1222_check.sh [--mutate]   (openimp #539, T30 readable rewrites of 2026-12-22)
#
# T30 functions rewritten from the machine lift into readable C and proven against tx-isp-t30.ko in Unicorn
# (tools/ko_emu/t33_binoracle.py, tests/tr1222_t30_*.spec; the bigI_t30_* specs of check_bigI_t30_1213 cover
# apical_custom_initialization, ldc_core_ops_init, ldc_pad_event_handle, mscaler_frame_channel_streamoff.isra.0
# and ncu_pad_event_handle):
#   frame_channel_unlocked_ioctl_raw   what is left of OEM 0x184f4: SET_BANKS 0x800456c5 and -ENOIOCTLCMD
#   spi_io_write_sample 0x1dd70        with the 0x4000 invert, the irq_masked check and the OEM return value
#   scene_mode                         one switch, the preset table looked up per entry like the OEM
#   apical_isp_core_ops_g_ctrl 0x8a14  the ids the OEM body still serves (the others answer -1 here by design)
# Source guard: the vendor-equal forms are present.  --mutate: a lost SET_BANKS result rule, the old SPI forms,
# a wrong flip shift or a lost table entry must fail.  Oracle part with T30_OEM_KO + T30_CORE_O, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() {  # $1 = file, $2 = fixed string
	grep -qF -- "$2" "$1" || { echo "t30_tr1222_check: missing in $(basename "$1"): $2"; return 1; }
}
run30() {
	need "$1" '	if (cmd != TX_ISP_T30_FRAME_IOCTL_SET_BANKS_OEM)' &&
	need "$1" '	if (ret == 0 || ret == -ENOIOCTLCMD)' &&
	need "$1" '		if (mask & 0x4000)	/* OEM 0x1dec8..0x1ded8 (lost by the first lift) */' &&
	need "$1" '		if (lock && !lock->irq_masked)	/* OEM 0x1dedc: only when not masked yet (the first lift always disabled) */' &&
	need "$1" '		return lock->irq_masked;	/* OEM 0x1de38: v0 is the flag just read (the first lift returned 0) */' &&
	need "$1" '		ctl[1] = (T30_GCTRL_U32(tuning, T30_GCTRL_OFF_HFLIP) << 16) |' &&
	need "$1" '			preset_bytes = (uint8_t *)(int32_t *)_GET_UCHAR_PTR(0xe8);' &&
	need "$1" '	return ok ? 0 : 5;' &&
	need "$1" '	APICAL_WRITE_32(0x40, ~customer[0] & (APICAL_READ_32(0x40) | 0x0c02da6c));' &&
	need "$1" '{ 40, 0x258, 0xffff }, { 43, 0x268, 0xffff },' &&
	need "$1" '	if (size - sizeof(*bin) != bin->body_size) {' &&
	need "$1" '	if (!(readl(ncu->sd.base + 4) & 0x10000) || ncu->ms_flag || list_empty(&ncu->infifo))' &&
	need "$1" '	return (int32_t)(uintptr_t)memset(chan, 0, 76);' &&
	need "$1" '	reg[0x18 / 4] = (w[8] << 8) | (w[9] << 16) | w[7] | (w[10] << 24);' &&
	need "$1" '	if (ldc && ldc->state == 4 && (readl(ldc->sd.base + 4) & 6) != 2 && ldc->frame_state == 0)' &&
	need "$1" '	ldc->uv_offset = fmt->pix.width * fmt->pix.height;' &&
	need "$1" '			if (&vin->sensors == &node->list)'
}
run30 "$F30" || exit 1
echo "t30_tr1222_check: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1))
		sed "$2" "$F30" > "$W/m.c"; run30 "$W/m.c" > /dev/null && { echo "t30_tr1222_check: mutant '$1' survived"; m=1; }
	}
	mutant banks 's/if (ret == 0 || ret == -ENOIOCTLCMD)/if (ret == 0)/'
	mutant spiinv 's/if (mask \& 0x4000)\t/if (0)\t/'
	mutant spimask 's/if (lock \&\& !lock->irq_masked)\t/if (lock)\t/'
	mutant spiret 's/return lock->irq_masked;\t/return 0;\t/'
	mutant flip 's/T30_GCTRL_OFF_HFLIP) << 16) |/T30_GCTRL_OFF_HFLIP) << 8) |/'
	mutant sceneret 's/return ok ? 0 : 5;/return 0;/'
	mutant custmask 's/| 0x0c02da6c));/| 0x0c02da6d));/'
	mutant custrow 's/{ 40, 0x258, 0xffff }, { 43, 0x268, 0xffff },/{ 40, 0x258, 0xffff },/'
	mutant ldcsize 's/if (size - sizeof(\*bin) != bin->body_size) {/if (size != bin->body_size) {/'
	mutant ncubusy 's/ || ncu->ms_flag || list_empty/ || list_empty/'
	mutant ldcreg 's/| w\[7\] | (w\[10\] << 24);/| w[7];/'
	mutant ldcidle 's/ \& 6) != 2 \&\& ldc->frame_state == 0)/ \& 6) != 2)/'
	mutant ldcuv 's/ldc->uv_offset = fmt->pix.width \* fmt->pix.height;/ldc->uv_offset = fmt->pix.width;/'
	[ $m = 0 ] || exit 1
	echo "t30_tr1222_check: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "t30_tr1222_check: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
if [ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_CORE_O:-}" ]; then
	for s in fci spi scene gctrl; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/tr1222_t30_$s.spec" --n "${N:-300}" --faultequal 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "t30_tr1222_check: oracle $s FAIL: $out"; exit 1; }
	done
	echo "t30_tr1222_check: T30 oracle ok (vendor == ours)"
else echo "t30_tr1222_check: T30 oracle SKIP (T30_OEM_KO / T30_CORE_O missing)"; fi
