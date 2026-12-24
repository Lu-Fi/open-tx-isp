#!/bin/sh
# check_t30_dis_2058.sh [--mutate]   (openimp #2058, T30 DIS block: dis_analyze_stats, dis_update_settings,
# validate_motion_vectors, iir_filter_v2)
#
# Vendor tx-isp-t30.ko: dis_analyze_stats 0x36758 passes two 2-word blocks (sp+24 dir, sp+16 res) to dis_analyze and
# stores out_x/y = dir, out_w/h = res, stab +0x38/+0x3a = dir x/y (the lift passed two single ints: stack overwrite);
# dis_update_settings 0x36620 writes words 1 / 2 (cols / rows) of the settings block (lift: words 0 / 1);
# validate_motion_vectors 0x375ac steps 24-byte records (0x375c4 li s5,24; lift: 6 bytes); iir_filter_v2 0x3707c keeps
# six words sp / fsp / csp (lift: three, one shared average).  Unicorn oracles tests/t30_dis_*_2058.spec on the tree
# object: 0 mismatches.  --mutate: the old forms compiled into the object (t30_mutobj.sh) must mismatch.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_dis_2058
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() { grep -qF -- "$1" "$F30" || { echo "$N: missing: $1"; exit 1; }; }
need '	if (dis_analyze((void *)dis->filter_addr, dis->motion_blocks, dir, res) == 0) {'
need '		dis->out_y = dir[1];'
need '		settings[2] = (new_reg_b & 0x1f00) >> 8;'
need '_Static_assert(sizeof(struct tx_isp_t30_motion_block) == 24, "tx_isp_t30_motion_block");'
need '	t30_iir_v2.csp[1] = cy;'
grep -q 'cols \* 6' "$F30" && { echo "$N: 6-byte motion step present"; exit 1; }
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ]; then echo "$N: SKIP (T30_OEM_KO missing; source ok)"; exit 0; fi
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_CORE_O / unicorn missing; source ok)"; exit 0; }
for s in stats settings mv iir; do
	out=$(t30_orc "$T30_CORE_O" t30_dis_${s}_2058)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle $s: $out"; exit 1; }
	echo "$N: oracle $s ok ($out)"
done
[ $mut = 1 ] || exit 0
t30_kill stats_y0 's/^\t\tdis->out_y = dir\[1\];$/\t\tdis->out_y = 0;/' t30_dis_stats_2058
t30_kill stats_staby 's/(unsigned short)dir\[1\];$/(unsigned short)res[0];/' t30_dis_stats_2058
t30_kill settings_words 's/^\t\tsettings\[1\] = new_reg_a \& 0x1f;$/\t\tsettings[0] = new_reg_a \& 0x1f;/' t30_dis_settings_2058
t30_kill mv_step6 's/^\t\t\tblock++;$/\t\t\tblock = (struct tx_isp_t30_motion_block *)((uintptr_t)block + 6);/' t30_dis_mv_2058
t30_kill iir_fsp 's/(int32_t)(7u \* (uint32_t)t30_iir_v2.fsp\[0\]) \/ 8)/(int32_t)(7u * (uint32_t)t30_iir_v2.fsp[0]) \/ 4)/' t30_dis_iir_2058
t30_kill iir_csp 's/(uint32_t)(t30_iir_v2.csp\[1\] \/ 2)/(uint32_t)(t30_iir_v2.csp[0] \/ 2)/' t30_dis_iir_2058
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
