#!/bin/sh
# check_ae_presets_1358.sh [--mutate] [driver]   (Lu-Fi/openimp#1358)
# Same gap class as #1355 / #1357 for the other AE / AWB tuning sets.  The vendor builds the AE / AWB contexts
# once per sensor / IMP session (T32/T33 lib_tisp_init, T23 tisp_init -> tiziano_ae_init) and every setter
# writes into them at once, so a set made before stream-on stays.  This driver builds them at stream-on.
# T32/T33 (tx_isp_t32_tunblk.c): every AE / AWB block setter records its set (TB_AE_R / TB_AWB_R -> tb_rec)
#      and t32_tunblk_replay puts this session's sets back after the AE attach (t32_tunctl_ae_attached) and
#      after the AWB attach (T32 t32_awbc_attach, T33 t33_awbc_attach); the replay does not record itself;
#      a new tuning session clears the log; the face AE is kept (T33 too) and replayed.
# T23: AE attr / freeze / expr / hist / target list / AE min are recorded and replayed after a fresh
#      t23_aelift_start; target list + AE min records go at a day/night refresh (stock reloads them there);
#      AWB cluster / ct trend are recorded and replayed after the stream-start bank load, dropped at the
#      day/night bank load; a new IMP session clears both.
# --mutate: each listed mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_tunblk.c" ] && [ -f "$d/t23/tx_isp_t23_tuning_ext.inc" ] \
	|| { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
F=check_ae_presets_1358
run() {
	b=$1/t32/tx_isp_t32_tunblk.c; u=$1/t32/tx_isp_t32_tunctl.c; h=$1/t32/tx_isp_t32_hw.c
	x=$1/t23/tx_isp_t23_tuning_ext.inc; g=$1/t23/tx_isp_t23_ae_oem_glue.inc; c=$1/t23/tx_isp_t23_core.c
	for op in 'tb_awb_set_weight(u32 ch, const void *buf)@TBR_AWB_WEIGHT' 'tb_awb_set_ct_trend_offset(u32 ch, const void *buf)@TBR_AWB_CTTREND' \
		'tb_awb_set_mode(u32 ch, const u32 *mode3)@TBR_AWB_MODE' 'tb_awb_set_start(u32 ch, const void *start)@TBR_AWB_START' \
		'tb_awb_set_frz(u32 ch, u32 frz)@TBR_AWB_FRZ' 'tb_awb_set_statis_location(u32 ch, const u8 *loc)@TBR_AWB_STATLOC' \
		'tb_ae_set_weight(u32 ch, const void *buf)@TBR_AE_WEIGHT' 'tb_ae_set_exprinfo(u32 ch, const void *buf)@TBR_AE_EXPR' \
		'tb_ae_set_scene(u32 ch, const void *buf)@TBR_AE_SCENE' 'tb_ae_set_exp_list(u32 ch, u32 n, const void *list)@TBR_AE_EXPLIST' \
		'tb_ae_set_ev_list(u32 ch, u32 n, const void *list)@TBR_AE_EVLIST' 'tb_ae_set_at_list(u32 ch, u32 n, const void *list)@TBR_AE_ATLIST' \
		'tb_ae_set_face_tune(u32 ch, const void *p0, const void *p1, const void *p2)@tb_rec_face' \
		'tb_ae_set_hist_bin(u32 ch, const u8 *bins)@TBR_AE_HISTBIN'; do
		sig=${op%@*}; tag=${op#*@}
		awk -v s="static int $sig" -v t="$tag" '$0 == s {p=1} p && /TB_AWB_R\(c, |TB_AE_R\(c, / && index($0, t) {ok=1} p && /^}/ {exit} END {exit !ok}' "$b" \
			|| { echo "$F: T32/T33 setter does not record: $sig"; return 1; }
		grep -q "case $tag" "$b" || [ "$tag" = tb_rec_face ] || { echo "$F: T32/T33 replay misses $tag"; return 1; }
	done
	grep -q 'case TBR_AE_FACETUNE:' "$b" || { echo "$F: T32/T33 replay misses the face tune"; return 1; }
	fn "$b" 'static void tb_rec(u32 op, u32 ch, u32 n, const void *buf, u32 len)' | grep -q 'if (READ_ONCE(tb_replayer) == current' \
		|| { echo "$F: T32/T33 the replay records its own sets"; return 1; }
	fn "$b" 'void t32_tunblk_replay(bool ae)' | grep -q 'WRITE_ONCE(tb_replayer, current);' \
		|| { echo "$F: T32/T33 replay does not mark itself"; return 1; }
	fn "$u" 'void t32_tunctl_ae_attached(void)' | grep -q 't32_tunblk_replay(true);' \
		|| { echo "$F: T32/T33 no AE replay after the AE attach"; return 1; }
	fn "$u" 'void t32_tunctl_ae_attached(void)' | grep -q 't32_tc_face_live(face);' \
		|| { echo "$F: T32/T33 no face AE replay"; return 1; }
	fn "$u" 'void t32_tunctl_session(u32 ch)' | grep -q 't32_tunblk_open(ch);' \
		|| { echo "$F: T32/T33 a new session keeps the old sets"; return 1; }
	awk '/^#ifdef TX_ISP_T33$/{t=1} t && $0 == "int t32_tx_os_tisp_ae_face_set(u32 ch, void *buf)" {f=1} f && /t32_tc_face_pend = true;/{ok=1} f && /^}/{exit} END{exit !ok}' "$u" \
		|| { echo "$F: T33 face AE set is not kept"; return 1; }
	grep -A3 't32_awbc_attach(bin + T32_AWB_PARAM' "$h" | grep -q 't32_tunblk_replay(false);' \
		|| { echo "$F: T32 no AWB replay after the AWB attach"; return 1; }
	grep -A3 't33_awbc_attach(bin + off' "$h" | grep -q 't32_tunblk_replay(false);' \
		|| { echo "$F: T33 no AWB replay after the AWB attach"; return 1; }
	for r in T23X_REC_HIST T23X_REC_ATL T23X_REC_MIN T23X_REC_ATTR T23X_REC_FREEZE T23X_REC_EXPR; do
		fn "$x" 'static long t23x_ae_control(bool get, uint32_t id, uint32_t *value)' | grep -q "t23x_rec_put_locked($r," \
			|| { echo "$F: T23 setter does not record: $r"; return 1; }
		fn "$x" 'static void t23x_rec_ae_replay_locked(uint32_t line_us)' | grep -q "case $r:" \
			|| { echo "$F: T23 replay misses $r"; return 1; }
	done
	fn "$g" 'static void t23_aelift_start(void)' | grep -A1 'if (!ret && !resume)$' | grep -q 't23x_rec_ae_replay_locked(evi.line_us);' \
		|| { echo "$F: T23 fresh start does not replay the AE sets"; return 1; }
	grep -A4 'T23_AELIFT_CALL(LA_tiziano_ae_dn_params_refresh, 0, 0, 0, 0);' "$c" | grep -q 't23x_rec_ae_dn_refresh();' \
		|| { echo "$F: T23 day/night refresh keeps stale at list / AE min sets"; return 1; }
	grep -A2 't23_aelift_session_open();' "$c" | grep -q 't23x_rec_session_open();' \
		|| { echo "$F: T23 a new session keeps the old sets"; return 1; }
	grep -A3 'stock tiziano_awb_init: cluster / trend objects from the IQ' "$c" | grep -q 't23x_rec_awb_replay();' \
		|| { echo "$F: T23 no AWB cluster / trend replay at stream start"; return 1; }
	grep -A2 'stock tiziano_awb_dn_params_refresh: cluster / trend objects' "$c" | grep -q 't23x_rec_awb_dn_refresh();' \
		|| { echo "$F: T23 day/night bank load keeps stale AWB sets"; return 1; }
	grep -q 't23x_awb_rec_cl_on = true;' "$x" && grep -q 't23x_awb_rec_tr_on = true;' "$x" \
		|| { echo "$F: T23 AWB cluster / trend set is not recorded"; return 1; }
	return 0
}
run "$d" || exit 1
echo "$F: ok (T32/T33 14 block setters recorded + replayed after AE / AWB attach, face AE; T23 6 AE + 2 AWB sets replayed)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 't32/tx_isp_t32_tunblk.c@ return 0, tb_rec(TBR_AE_SCENE, ch, 0, buf, 40))@ return 0, (void)0)' \
	 't32/tx_isp_t32_tunblk.c@TB_AWB_R(c, return 0, tb_rec(TBR_AWB_MODE, ch, 0, mode3, 12))@TB_AWB(c, return 0)' \
	 't32/tx_isp_t32_tunblk.c@		case TBR_AE_EXPR: @		case 99: ' \
	 't32/tx_isp_t32_tunblk.c@if (READ_ONCE(tb_replayer) == current || !buf)@if (!buf)' \
	 't32/tx_isp_t32_tunctl.c@	t32_tunblk_replay(true);@	;' \
	 't32/tx_isp_t32_tunctl.c@	t32_tunblk_open(ch);@	;' \
	 't32/tx_isp_t32_hw.c@			t32_tunblk_replay(false);	/* AWB sets of this session (#1358) */@			;' \
	 't32/tx_isp_t32_hw.c@		t32_tunblk_replay(false);	/* AWB sets of this session (#1358) */@		;' \
	 't23/tx_isp_t23_tuning_ext.inc@		t23x_rec_put_locked(T23X_REC_ATL, true, list, sizeof(list));@' \
	 't23/tx_isp_t23_tuning_ext.inc@		case T23X_REC_EXPR:@		case 99:' \
	 't23/tx_isp_t23_ae_oem_glue.inc@		t23x_rec_ae_replay_locked(evi.line_us);@		;' \
	 't23/tx_isp_t23_core.c@        t23x_rec_ae_dn_refresh();@' \
	 't23/tx_isp_t23_core.c@        t23x_rec_awb_replay();@' \
	 't23/tx_isp_t23_core.c@        t23x_rec_session_open();@'; do
	mkdir -p "$T/t32" "$T/t23"
	cp "$d"/t32/tx_isp_t32_tunblk.c "$d"/t32/tx_isp_t32_tunctl.c "$d"/t32/tx_isp_t32_hw.c "$T/t32/"
	cp "$d"/t23/tx_isp_t23_tuning_ext.inc "$d"/t23/tx_isp_t23_ae_oem_glue.inc "$d"/t23/tx_isp_t23_core.c "$T/t23/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" 2>/dev/null \
		|| { echo "$F: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "$F: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "$F: --mutate ok ($n/14)"
