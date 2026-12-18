#!/bin/sh
# check_faceawb_getters_1359.sh [--mutate] [driver]   (Lu-Fi/openimp#1359, #1358 getters)
# T32/T33 face AWB: the vendor tisp_awb_face_set / _get (T32 0xacee0 / 0xaceb8, T33 0xf9af8 / 0xf9ad0) call
# tisp_awb_api_set_face / _get_face on the live AWB (T32 0x3be54 -> tisp_awb_face_pos 0x3b224, window
# 0x160e0 / 0x160e4 + trigger 0x16010; T33 0x3bc44, list 29 slots 37 / 38, table awb_face_info).
# The tuning path must call the ported block functions, record the set and replay it after the AWB attach.
# #1358 getters: before the first attach AWB weight / CT trend / AE weight answer the bin section plus the
# recorded sets (vendor: the session context), and partial AE weight / exp list sets are not collapsed.
# --mutate: each listed mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_tunblk.c" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
F=check_faceawb_getters_1359
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
# T32 (#else) / T33 (#ifdef TX_ISP_T33) body of a function defined in both branches
fn33() { awk -v h="$2" '/^#ifdef TX_ISP_T33$/{t=1} /^#else$/{if(t)t=2} /^#endif$/{t=0} t==1 && $0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
fn32() { awk -v h="$2" '/^#ifdef TX_ISP_T33$/{t=1} /^#else$/{if(t)t=2} /^#endif$/{t=0} t==2 && $0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	b=$1/t32/tx_isp_t32_tunblk.c; u=$1/t32/tx_isp_t32_tunctl.c
	fn "$u" 'int t32_tx_os_tisp_awb_face_set(u32 ch, void *buf)' | grep -q 't32_tunblk_awb_face_set(ch, buf);' \
		|| { echo "$F: face AWB set does not reach the AWB"; return 1; }
	fn "$u" 'int t32_tx_os_tisp_awb_face_get(u32 ch, void *buf)' | grep -q 'if (!t32_tunblk_awb_face_get(ch, buf))' \
		|| { echo "$F: face AWB get does not read the AWB"; return 1; }
	s32=$(fn32 "$b" 'static int tb_awb_set_face(u32 ch, const u8 *in)')
	echo "$s32" | grep -q 'TB_AWB_R(c, return -1, tb_rec(TBR_AWB_FACE, ch, 0, in, 20))' \
		|| { echo "$F: T32 face AWB set is not recorded"; return 1; }
	echo "$s32" | grep -q 't32_awb_api_set_face(&c, ch, in, tb_awb_face_pos, &c);' \
		|| { echo "$F: T32 face AWB set skips tisp_awb_api_set_face"; return 1; }
	fn "$b" 'static void tb_awb_face_pos(void *priv, u32 ch, u32 flag, u32 face_x0, u32 face_x1, u32 face_y0, u32 face_y1)' \
		| grep -q 't32_awb_face_pos(priv, flag, face_x0, face_x1, face_y0, face_y1, tb_awb_face_wr, tb_awb_face_trig, NULL);' \
		|| { echo "$F: T32 tisp_awb_face_pos not called"; return 1; }
	grep -q 'static void tb_awb_face_wr(void \*p, u32 reg, u32 val) { t32_hw_wr(reg, val); }' "$b" \
		&& grep -q 'static void tb_awb_face_trig(void \*p, u32 kind, u32 arg) { t32_hw_wr(T32_AWB_TRIG, 1); }' "$b" \
		|| { echo "$F: T32 face window / trigger not written"; return 1; }
	fn32 "$b" 'static int tb_awb_get_face(u32 ch, u8 *out)' | grep -q 't32_awb_api_get_face(&c, out);' \
		|| { echo "$F: T32 face AWB get skips tisp_awb_api_get_face"; return 1; }
	s33=$(fn33 "$b" 'static int tb_awb_set_face(u32 ch, const u8 *in)')
	echo "$s33" | grep -q 'tb_rec(TBR_AWB_FACE, ch, 0, in, 20);' || { echo "$F: T33 face AWB set is not recorded"; return 1; }
	echo "$s33" | grep -q 't33_awbm_set_face(&o, ch,' || { echo "$F: T33 face AWB set skips tisp_awb_api_set_face"; return 1; }
	echo "$s33" | grep -q 't33_awb_list_refresh();' || { echo "$F: T33 face AWB set does not refresh list 29"; return 1; }
	grep -q 'static void tb_awb_face_reg(u32 ch, u32 mod, u32 slot, u32 val) { t33_awb_list_slot(slot, val); }' "$b" \
		|| { echo "$F: T33 face window not written to list 29"; return 1; }
	fn33 "$b" 'static int tb_awb_get_face(u32 ch, u8 *out)' | grep -q 't33_awbm_get_face(tb_awb_face_tab, ch % 3, out);' \
		|| { echo "$F: T33 face AWB get does not read awb_face_info"; return 1; }
	grep -q 'case TBR_AWB_FACE: tb_awb_set_face(r->ch, r->d); break;' "$b" || { echo "$F: face AWB not replayed"; return 1; }
	fn "$b" 'static int tb_awb_get_weight(u32 ch, void *buf)' | grep -q 'TB_AWB(c, return tb_pre_awb_weight(ch, buf))' \
		|| { echo "$F: AWB weight get answers zeros before the attach"; return 1; }
	fn "$b" 'static int tb_awb_get_ct_trend_offset(u32 ch, void *buf)' | grep -q 'TB_AWB(c, return tb_pre_awb_ct_trend(ch, buf))' \
		|| { echo "$F: CT trend get answers zeros before the attach"; return 1; }
	fn "$b" 'static int tb_ae_get_weight(u32 ch, void *buf)' | grep -q 'TB_AE(c, return tb_pre_ae_weight(ch, buf))' \
		|| { echo "$F: AE weight get answers zeros before the attach"; return 1; }
	for p in 'static int tb_pre_awb_weight(u32 ch, u8 *out)@r = tb_rec_last(TBR_AWB_WEIGHT, ch);' \
		 'static int tb_pre_awb_ct_trend(u32 ch, u8 *out)@r = tb_rec_last(TBR_AWB_CTTREND, ch);' \
		 'static int tb_pre_ae_weight(u32 ch, u8 *out)@if (tb_log[i].op != TBR_AE_WEIGHT || tb_log[i].ch != ch)' \
		 'static int tb_pre_awb_weight(u32 ch, u8 *out)@t32_awb_get_weight(&c, out);' \
		 'static int tb_pre_ae_weight(u32 ch, u8 *out)@t32_aea_get_weight(&c, out);'; do
		fn "$b" "${p%@*}" | grep -qF "${p#*@}" || { echo "$F: ${p%@*}: missing ${p#*@}"; return 1; }
	done
	fn "$b" 'static bool tb_rec_full(u32 op, u32 n, const u8 *d)' | grep -q 'return t32_ld32(d, 0) == 1 && t32_ld32(d, 4) == 1;' \
		|| { echo "$F: a partial AE weight set replaces the older ones"; return 1; }
	fn "$b" 'static bool tb_rec_full(u32 op, u32 n, const u8 *d)' | grep -q 'return n == 1;' \
		|| { echo "$F: an exp list enable-only set replaces the list set"; return 1; }
	return 0
}
run "$d" || exit 1
echo "$F: ok (T32/T33 face AWB on the live AWB + replay; AWB weight / CT trend / AE weight before the attach)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 't32/tx_isp_t32_tunctl.c@	t32_tunblk_awb_face_set(ch, buf);@	;' \
	 't32/tx_isp_t32_tunctl.c@	if (!t32_tunblk_awb_face_get(ch, buf))@	if (0)' \
	 't32/tx_isp_t32_tunblk.c@	t32_awb_api_set_face(&c, ch, in, tb_awb_face_pos, &c);@	;' \
	 't32/tx_isp_t32_tunblk.c@TB_AWB_R(c, return -1, tb_rec(TBR_AWB_FACE, ch, 0, in, 20))@TB_AWB(c, return -1)' \
	 't32/tx_isp_t32_tunblk.c@{ t32_hw_wr(T32_AWB_TRIG, 1); }@{ }' \
	 't32/tx_isp_t32_tunblk.c@	t33_awbm_set_face(&o, ch,@	(void)(&o, ch,' \
	 't32/tx_isp_t32_tunblk.c@	tb_rec(TBR_AWB_FACE, ch, 0, in, 20);@	;' \
	 't32/tx_isp_t32_tunblk.c@		case TBR_AWB_FACE: @		case 99: ' \
	 't32/tx_isp_t32_tunblk.c@TB_AWB(c, return tb_pre_awb_weight(ch, buf))@TB_AWB(c, return tb_zero(buf, 1024))' \
	 't32/tx_isp_t32_tunblk.c@TB_AE(c, return tb_pre_ae_weight(ch, buf))@TB_AE(c, return tb_zero(buf, 458))' \
	 't32/tx_isp_t32_tunblk.c@	r = tb_rec_last(TBR_AWB_CTTREND, ch);@	r = NULL;' \
	 't32/tx_isp_t32_tunblk.c@		return t32_ld32(d, 0) == 1 && t32_ld32(d, 4) == 1;@		return true;'; do
	mkdir -p "$T/t32"
	cp "$d"/t32/tx_isp_t32_tunblk.c "$d"/t32/tx_isp_t32_tunctl.c "$T/t32/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" 2>/dev/null \
		|| { echo "$F: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "$F: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "$F: --mutate ok ($n/12)"
