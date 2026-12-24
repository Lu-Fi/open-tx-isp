#!/bin/sh
# check_ho1224_t32_glue.sh [driver] [--mutate]   (Lu-Fi/openimp#1820, hand oracle 2026-12-24)
# Small T32 / T33 glue functions of our own (tools/ko_emu/t3x_alias.tsv NOVENDOR), each cut out of the driver source
# and compared with the model in ho1224_t32_glue_host.c on random and edge states:
#   awbc_mx_set (T32 with and without CONFIG_MIPS, T33): MXU2 selftest once per stream, flag and hooks per frame (#1342);
#   awbc_recover (T32): forwards to t32_awb_recover_step; the reference is the in-line rule the driver had before (#1348),
#     so a mutation of the callee dies through the forwarder;
#   t32_core_proc_exit (T32, T33): proc entries, directory, safe to run twice;
#   t32_flk_frame: oimp_flicker_plus wiring (#1341) through the real driver/common/tx_isp_flicker.h, scenes with fixed
#     outcomes (flag rises on moving bands, AUTO gate, blind frame rates) plus a random walk against direct calls;
#   t33_osd_r11e_printf, t33_msca_scaler_level_set_nl (T33, #1495).
# --mutate: the unchanged source must pass first, then every source mutation (callee mutations included) must fail.
here=$(cd "$(dirname "$0")" && pwd)
mutate=0
[ "$1" = --mutate ] && { mutate=1; shift; }
d=${1:-$here/../driver}
[ "$2" = --mutate ] && mutate=1
CC=${CC:-cc}
N=check_ho1224_t32_glue
A32=t32/tx_isp_t32_awbc.c; A33=t33/tx_isp_t33_awbc.c; CORE=t32/tx_isp_t32_core.c; FLK=t32/tx_isp_t32_flkplus.c; OSD=t33/tx_isp_t33_osd.c
[ -f "$d/$A32" ] && [ -f "$d/$OSD" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
need() { [ -s "$1" ] || { echo "$N: $2 not found"; return 1; }; }
run() {		# run <driver dir> <rounds>: 0 = the model agrees in every unit, 3 = no build
	D=$1; R=$2; t=$(mktemp -d) || return 2; rc=0
	one() {		# one <label> <cc flags...>
		l=$1; shift
		if $CC -O1 -Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-sign-compare -Wno-maybe-uninitialized "$@" "$here/ho1224_t32_glue_host.c" -o "$t/h" 2> "$t/cc.log"; then
			timeout 300 "$t/h" "$R" > "$t/out" 2>&1 || { [ $rc -eq 3 ] || rc=1; echo "$N: $l"; head -4 "$t/out"; }
		else
			echo "$N: host build failed ($l)"; head -5 "$t/cc.log"; rc=3
		fi
	}
	grep -E '^#define T32_AWB_MX_ON[[:space:]]' "$D/t32/tx_isp_t32_awbdet.h" > "$t/mx.h"; need "$t/mx.h" T32_AWB_MX_ON || rc=1
	# awbc_mx_set, T32: the CONFIG_MIPS hook block + the body
	{ awk '/^#ifdef CONFIG_MIPS$/{p=1} p{print} p&&/^#endif$/{exit}' "$D/$A32"; fbody "$D/$A32" awbc_mx_set; } > "$t/mx32.h"
	fbody "$D/$A32" awbc_mx_set > "$t/f.c"; need "$t/f.c" "awbc_mx_set (T32)" || rc=1
	one "awbc_mx_set T32 host" -DUNIT_MX -DMXSTATS=t32_awbc_stats -DMX_NULL_HOOKS=1 -DHO_DEFS="\"$t/mx.h\"" -DHO_FUNCS="\"$t/mx32.h\""
	one "awbc_mx_set T32 MIPS" -DUNIT_MX -DMXSTATS=t32_awbc_stats -DCONFIG_MIPS=1 -DHO_DEFS="\"$t/mx.h\"" -DHO_FUNCS="\"$t/mx32.h\""
	{ grep -E '^static void awbc_mxu_(begin|end)\(void\) \{' "$D/$A33"; fbody "$D/$A33" awbc_mx_set; } > "$t/mx33.h"
	fbody "$D/$A33" awbc_mx_set > "$t/f.c"; need "$t/f.c" "awbc_mx_set (T33)" || rc=1
	one "awbc_mx_set T33" -DUNIT_MX -DMXSTATS=awbc_st -DHO_DEFS="\"$t/mx.h\"" -DHO_FUNCS="\"$t/mx33.h\""
	# awbc_recover, T32
	{ grep -E '^static (u16 rec_ref_r, rec_ref_b|unsigned int rec_cnt, rec_armed);$' "$D/$A32"; fbody "$D/$A32" awbc_recover; } > "$t/rec.h"
	fbody "$D/$A32" awbc_recover > "$t/f.c"; need "$t/f.c" awbc_recover || rc=1
	one "awbc_recover T32" -DUNIT_REC -I"$D/t32" -DHO_FUNCS="\"$t/rec.h\""
	# t32_core_proc_exit
	fbody "$D/$CORE" t32_core_proc_exit > "$t/proc.h"; need "$t/proc.h" t32_core_proc_exit || rc=1
	one "t32_core_proc_exit T32" -DUNIT_PROC -DHO_FUNCS="\"$t/proc.h\""
	one "t32_core_proc_exit T33" -DUNIT_PROC -DTX_ISP_T33 -DHO_FUNCS="\"$t/proc.h\""
	# t32_flk_frame
	sed -n '/^int t32_ae_flicker_detect\( = [0-9]*\)\{0,1\};$/,/^static unsigned int t32_flk_blind_runs;$/p' "$D/$FLK" > "$t/flkt.h"; need "$t/flkt.h" "flkplus variables" || rc=1
	fbody "$D/$FLK" t32_flk_frame > "$t/flk.h"; need "$t/flk.h" t32_flk_frame || rc=1
	one "t32_flk_frame" -DUNIT_FLK -I"$D/common" -DHO_TYPES="\"$t/flkt.h\"" -DHO_FUNCS="\"$t/flk.h\""
	# T33 OSD glue
	grep -E '^#define T33_OSD_CH[[:space:]]' "$D/$OSD" > "$t/osd_d.h"; need "$t/osd_d.h" T33_OSD_CH || rc=1
	for f in refresh_done t33_osd_r11e_printf t33_msca_scaler_level_set_nl; do
		fbody "$D/$OSD" $f > "$t/f.c"; need "$t/f.c" $f || rc=1
		cat "$t/f.c"
	done > "$t/osd.h"
	one "T33 OSD glue" -DUNIT_OSD -DHO_DEFS="\"$t/osd_d.h\"" -DHO_FUNCS="\"$t/osd.h\""
	rm -rf "$t"
	return $rc
}
run "$d" 20000 || { echo "$N: FAILED"; exit 1; }
echo "$N: ok (awbc_mx_set T32/T33, awbc_recover, t32_core_proc_exit, t32_flk_frame, t33_osd_r11e_printf, t33_msca_scaler_level_set_nl against the model)"
[ $mutate = 1 ] || exit 0
k=0; n=0
mut() {		# mut <name> <file> <sed script>
	n=$((n + 1)); m=$(mktemp -d); mkdir -p "$m/t32" "$m/t33" "$m/common"
	cp "$d/$A32" "$d/$CORE" "$d/$FLK" "$d"/t32/tx_isp_t32_awb*.h "$d"/t32/tx_isp_t32_stats*.h "$d"/t32/tx_isp_t32_mxu2.h "$m/t32/"
	cp "$d/$A33" "$d/$OSD" "$m/t33/"; cp "$d/common/tx_isp_flicker.h" "$m/common/"
	sed -i "$3" "$m/$2" || echo "$N: mutation $1: sed failed"
	if cmp -s "$m/$2" "$d/$2"; then echo "$N: mutation $1 did not change the source"
	else
		run "$m" 4000 >/dev/null 2>&1
		case $? in 0) echo "$N: mutation $1 survived";; 3) echo "$N: mutation $1 does not build (no proof)";; *) k=$((k + 1));; esac
	fi
	rm -rf "$m"
}
MX='/^static void awbc_mx_set/,/^}/'
for af in $A32 $A33; do
	sc=$(basename $(dirname $af))
	mut ${sc}_mx_retest $af "$MX"'{/mx_tested = true;/d}'
	mut ${sc}_mx_one_test $af "$MX"'s/^\t\t\tt32_awb_sums_mx_selftest(ai.a.par, p, s, ctd, \([a-z_]*\), \([a-z_]*\));$/\t\t\t1;/'
	mut ${sc}_mx_or $af "$MX"'s/, \([a-z_]*\), \([a-z_]*\)) \&\&$/, \1, \2) ||/'
	mut ${sc}_mx_alloc $af "$MX"'s/mx_ok = p \&\& s \&\& /mx_ok = /'
	mut ${sc}_mx_size $af "$MX"'s/struct t32_awb_state \*s = vmalloc(2 \* sizeof(\*s));/struct t32_awb_state *s = vmalloc(sizeof(*s));/'
	mut ${sc}_mx_leak $af "$MX"'{/^\t\tvfree(s);$/d}'
	mut ${sc}_mx_fail_count $af "$MX"'{/mx_fail++;/d}'
	mut ${sc}_mx_flag $af "$MX"'s/ctd->mx = mx_ok ? T32_AWB_MX_ON : 0;/ctd->mx = T32_AWB_MX_ON;/'
	mut ${sc}_mx_off $af "$MX"'s/^\t\tctd->mx = 0;$/\t\t;/'
	mut ${sc}_mx_stat $af "$MX"'{/\.mx = mx_ok;/d}'
	mut ${sc}_mx_end_hook $af "$MX"'s/ctd->mx_end = \([a-z_]*\);/ctd->mx_end = ctd->mx_begin;/'
	mut ${sc}_mx_begin_arg $af 's/kernel_mxu_begin_partial(0); }/kernel_mxu_begin_partial(1); }/'
done
mut t32_mx_no_hooks $A32 "$MX"'s/if (!READ_ONCE(awb_mxu) || !b) {/if (!READ_ONCE(awb_mxu)) {/'
mut t32_mx_param $A32 "$MX"'s/if (!READ_ONCE(awb_mxu) || !b) {/if (!b) {/'
mut t33_mx_param $A33 "$MX"'s/if (!ACCESS_ONCE(awb_mxu)) {/if (0) {/'
mut mx_on_value t32/tx_isp_t32_awbdet.h 's/^#define T32_AWB_MX_ON 0x4d585532u/#define T32_AWB_MX_ON 0x4d585533u/'
REC='/^static void awbc_recover/,/^}/'
mut rec_fired $A32 "$REC"'s/^\t\tawb_recover_fired++;$/\t\t;/'
mut rec_always $A32 "$REC"'s/^\t\tawb_recover_fired++;$/\t\t;\n\tawb_recover_fired++;/'
mut rec_param $A32 "$REC"'s/t32_awb_recover_step(ACCESS_ONCE(awb_recover), rc,/t32_awb_recover_step(1, rc,/'
mut rec_refused $A32 "$REC"'s/t32_awb_recover_step(ACCESS_ONCE(awb_recover), rc,/t32_awb_recover_step(ACCESS_ONCE(awb_recover), 0,/'
mut rec_path $A32 "$REC"'s/\&proc.rc, \&proc.path,/\&proc.rc, \&proc.rc,/'
mut rec_refs $A32 "$REC"'s/\&rec_ref_r, \&rec_ref_b,/\&rec_ref_b, \&rec_ref_r,/'
mut rec_cnt $A32 "$REC"'s/\&rec_cnt, \&rec_armed))/\&rec_armed, \&rec_cnt))/'
mut callee_rec_thr t32/tx_isp_t32_awb_plus.h 's/^#define T32_AWB_RECOVER_THR 24U$/#define T32_AWB_RECOVER_THR 23U/'
mut callee_rec_count t32/tx_isp_t32_awb_plus.h 's/if (++\*cnt < n)/if (++*cnt <= n)/'
mut callee_rec_restart t32/tx_isp_t32_awb_plus.h 's/\t\tst->lg_have = 0;/\t\tst->lg_calm = 0;/'
PE='/^static void t32_core_proc_exit/,/^}/'
mut proc_keep_ptr $CORE "$PE"'{/core.proc = NULL;/d}'
mut proc_no_dir $CORE "$PE"'{/proc_remove(core.proc);/d}'
mut proc_entry $CORE "$PE"'{/remove_proc_entry("isp-w02", core.proc);/d}'
mut proc_name $CORE "$PE"'s/remove_proc_entry("isp-m0", core.proc);/remove_proc_entry("isp-m1", core.proc);/'
mut proc_unchecked $CORE "$PE"'s/^\tif (core.proc) {$/\tif (1) {/'
mut proc_t33 $CORE "$PE"'{/t33_tisp_proc_exit();/d}'
mut proc_dir_first $CORE "$PE"'{/^\t\tproc_remove(core.proc);$/d;s/^\t\tremove_proc_entry("isp-m0", core.proc);$/\t\tproc_remove(core.proc);\n\t\tremove_proc_entry("isp-m0", core.proc);/}'
FL='/^void t32_flk_frame/,/^}/'
mut flk_shift $FLK "$FL"'s/zones\[i\] = smp\[i\] >> 4;/zones[i] = smp[i] >> 3;/'
mut flk_grid $FLK "$FL"'s/if (nz == TX_ISP_FLK_ZONES)/if (nz >= TX_ISP_FLK_ZONES - 1)/'
mut flk_enable $FLK "$FL"'s/ACCESS_ONCE(t32_ae_flicker_detect) || au,/ACCESS_ONCE(t32_ae_flicker_detect),/'
mut flk_enable_auto $FLK "$FL"'s/ACCESS_ONCE(t32_ae_flicker_detect) || au,/au,/'
mut flk_hold $FLK "$FL"'s/ACCESS_ONCE(t32_antiflicker_auto_hold));/TX_ISP_FLK_AUTO_HOLD);/'
mut flk_fps_swap $FLK "$FL"'s/tx_isp_flicker_blind(hz, fps >> 16, fps \& 0xffff);/tx_isp_flicker_blind(hz, fps \& 0xffff, fps >> 16);/'
mut flk_blind_any $FLK "$FL"'s/blind = au \&\& tx_isp_flicker_blind/blind = tx_isp_flicker_blind/'
mut flk_blind_open $FLK "$FL"'s/= !blind \&\& tx_isp_flicker_auto_short(\&t32_flk, au);/= tx_isp_flicker_auto_short(\&t32_flk, au);/'
mut flk_blind_count $FLK "$FL"'{/t32_flk_blind_runs++;/d}'
mut flk_on_word $FLK "$FL"'s/ACCESS_ONCE(t32_flk_on) = t32_flk.on;/ACCESS_ONCE(t32_flk_on) = 1;/'
mut flk_auto_arg $FLK "$FL"'s/tx_isp_flicker_auto_short(\&t32_flk, au);/tx_isp_flicker_auto_short(\&t32_flk, 1);/'
mut flk_default_on $FLK 's/^int t32_ae_flicker_detect;$/int t32_ae_flicker_detect = 1;/'
mut flk_default_hold $FLK 's/^static unsigned int t32_antiflicker_auto_hold = TX_ISP_FLK_AUTO_HOLD;$/static unsigned int t32_antiflicker_auto_hold = 15;/'
mut callee_flk_thr common/tx_isp_flicker.h 's/^#define TX_ISP_FLK_PARA_INIT\t{ 20, 30, 14, 5 }$/#define TX_ISP_FLK_PARA_INIT\t{ 20000, 30, 14, 5 }/'
mut callee_flk_gate common/tx_isp_flicker.h 's/return auto_mode \&\& f->on \&\& !f->latch \&\& !f->flag;/return auto_mode \&\& f->on \&\& !f->flag;/'
mut callee_flk_blind common/tx_isp_flicker.h 's/return rem \* 16U < fps_num || rem \* 16U > 15U \* fps_num;/return rem * 16U > 15U * fps_num;/'
SL='/^static int t33_msca_scaler_level_set_nl/,/^}/'
mut osd_ch $OSD "$SL"'s/if (ch >= T33_OSD_CH || !attr_get())/if (ch > T33_OSD_CH || !attr_get())/'
mut osd_attr $OSD "$SL"'s/if (ch >= T33_OSD_CH || !attr_get())/if (ch >= T33_OSD_CH)/'
mut osd_err $OSD "$SL"'s/return -1;/return -EINVAL;/'
mut osd_refresh_word $OSD "$SL"'{/cur_refresh = 0;/d}'
mut osd_set_ch $OSD "$SL"'s/t33_set_scaler_level_control_set(msca_info, mscaCfgMode, 0, buf);/t33_set_scaler_level_control_set(msca_info, mscaCfgMode, ch, buf);/'
mut osd_refresh_fail $OSD "$SL"'s/refresh_done(!r);/refresh_done(r);/'
mut osd_refresh_always $OSD "$SL"'s/refresh_done(!r);/refresh_done(1);/'
mut osd_no_refresh $OSD "$SL"'{/refresh_done(!r);/d}'
mut osd_refresh_locked $OSD "$SL"'{/^\tspin_unlock_irqrestore(&t33_attr_lock, fl);$/d;s/^\trefresh_done(!r);$/\trefresh_done(!r);\n\tspin_unlock_irqrestore(\&t33_attr_lock, fl);/}'
mut osd_unlocked $OSD "$SL"'{/spin_lock_irqsave(&t33_attr_lock, fl);/d;/spin_unlock_irqrestore(&t33_attr_lock, fl);/d}'
mut osd_ret $OSD "$SL"'s/^\treturn r;$/\treturn 0;/'
mut osd_refresh_done $OSD '/^static void refresh_done/,/^}/s/^\tif (r)$/\tif (!r)/'
PR='/^int t33_osd_r11e_printf/,/^}/'
mut pr_size $OSD "$PR"'s/char b\[160\];/char b[128];/'
mut pr_fmt $OSD "$PR"'s/return isp_printf(level, "%s", b);/return isp_printf(level, b);/'
mut pr_level $OSD "$PR"'s/return isp_printf(level, "%s", b);/return isp_printf(0, "%s", b);/'
mut pr_ret $OSD "$PR"'s/return isp_printf(level, "%s", b);/isp_printf(level, "%s", b); return 0;/'
echo "$N: $k/$n source mutations killed"
[ $k -eq $n ] && [ $n -gt 0 ]
