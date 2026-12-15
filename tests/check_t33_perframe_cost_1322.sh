#!/bin/sh
# check_t33_perframe_cost_1322.sh [driver]   (Lu-Fi/openimp#1322)
# Source guard for the per-frame cost fixes of the T33 / T32 AWB and the T33 LCE (the measured proof is
# tests/t33_awbct_host.sh / tests/t33_lcepf_host.sh, which need the vendor module):
#  - the word accessors of ported blocks that run per frame are not memcpy calls (the kernel build is
#    -ffreestanding: memcpy(&v, p, 4) is a real call; the T33 AWB made 7369 of them per frame);
#  - the T33 LCE statistics readers (irq 8 / irq 30) load words, not bytes;
#  - the ct detection runs its weighted sums with MXU2 when the MXU2 flag is on, and both drivers run the sums
#    selftest before they set the flag; the flag is on by default on the T33 as on the T32;
#  - the 32 bit accessors of the ported AE / AWB / AF / defog blocks are one load in line, not four byte loads
#    (66 k of the 178 k instructions of a T33 AE frame; measured by tests/t33_aecost_host.sh).
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t33_awbL.h" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
body() { awk -v F="$2" '$0 ~ "^static .*" F "\\(" {p=1} p {print} p && (/^}/ || /^static .*}$/) {exit}' "$1"; }
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0
	for f in t33_aL_r32 t33_aL_r16 t33_aL_w32 t33_aL_w16; do
		body "$D/t32/tx_isp_t33_awbL.h" $f | grep -q 'memcpy(' && { echo "check_t33_perframe_cost: $f is a memcpy call"; n=$((n + 1)); }
	done
	for f in t32_tmo_rd32 t32_tmo_wr32; do
		body "$D/t32/tx_isp_t32_tmo.h" $f | grep -q 'memcpy(' && { echo "check_t33_perframe_cost: $f is a memcpy call"; n=$((n + 1)); }
	done
	body "$D/t32/tx_isp_t32_ivdcdrv.c" t32_ivdc_wr32 | grep -q 'memcpy(' && { echo "check_t33_perframe_cost: t32_ivdc_wr32 is a memcpy call"; n=$((n + 1)); }
	for l in 'dst\[0\] = (u16)(t33_lcepf_st16(src) & 0x3fff);' 'dst\[1\] = (u16)(t33_lcepf_st16(src + 2) & 0x3fff);' 'c->lsfgl\[i\] = (u16)(t33_lcepf_st16(b + 2 \* i) & 0x7fff);' \
		 'c->hist\[i\] = (u16)(t33_lcepf_st16(b + T33_LCEPF_ZONE_HIST_OFF + 2 \* i) & 0x7fff);' \
		 'return \*(const t33_lcepf_u16 \*)p;'; do
		grep -q "$l" "$D/t32/tx_isp_t33_lcepf.h" || { echo "check_t33_perframe_cost: LCE statistics not read as words: $l"; n=$((n + 1)); }
	done
	grep -q 'r = t32_awb_ct_detect_sums_mx(a, d, valid);' "$D/t32/tx_isp_t32_awbdet.h" || { echo "check_t33_perframe_cost: ct detection without the MXU2 sums"; n=$((n + 1)); }
	for f in t32/tx_isp_t32_awbc.c t33/tx_isp_t33_awbc.c; do
		grep -q 't32_awb_sums_mx_selftest(ai.a.par, p, s, ctd, ' "$D/$f" || { echo "check_t33_perframe_cost: $f sets the MXU2 flag without the sums selftest"; n=$((n + 1)); }
	done
	# the 32 bit accessors of the ported blocks: one load / store in line on a little endian build
	for l in 'return ((const struct t32_le_u32 \*)(p + o))->v;' '((struct t32_le_u32 \*)(p + o))->v = v;' '^#define T32_LE_WORDS 1'; do
		grep -q "$l" "$D/t32/tx_isp_t32_stats.h" || { echo "check_t33_perframe_cost: tx_isp_t32_stats.h word accessor byte by byte: $l"; n=$((n + 1)); }
	done
	body "$D/t32/tx_isp_t32_stats.h" t32_aea_cpy | grep -q 'memcpy(dst, src, n);' || { echo "check_t33_perframe_cost: t32_aea_cpy is a byte loop"; n=$((n + 1)); }
	for fl in 'tx_isp_t33_blk.h|struct t33_le_u32 \*)p)->v' 'tx_isp_t33_stats.h|struct t33_st_u32 \*)p)->v' 'tx_isp_t33_defogpf.h|struct t33_dpf_w \*)(p))->v' \
		  'tx_isp_t33_afalgo.h|struct t33_afa_w \*)p)->v' 'tx_isp_t33_af.h|struct t33_af_w \*)(p))->v' 'tx_isp_t32_af.h|struct t32_af_w \*)(p + o))->v' \
		  'tx_isp_t32_awb.h|struct t32_awb_u32_w \*)(raw + off))->v'; do
		grep -q "${fl#*|}" "$D/t32/${fl%%|*}" || { echo "check_t33_perframe_cost: ${fl%%|*} word accessor byte by byte"; n=$((n + 1)); }
	done
	grep -q '^static unsigned int awb_mxu = 1;' "$D/t33/tx_isp_t33_awbc.c" || { echo "check_t33_perframe_cost: T33 AWB MXU2 not on by default (the vendor runs tisp_awb_ct_detect_simd_3 in MXU2)"; n=$((n + 1)); }
	return $n
}
run "$d"; fail=$?
if [ -z "$1" ]; then
	T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; m=0; miss=0
	while IFS='|' read -r f e; do
		[ -n "$f" ] || continue
		m=$((m + 1)); rm -rf "$T/d"; mkdir -p "$T/d/t32" "$T/d/t33"
		cp "$d"/t32/tx_isp_t32_stats.h "$d"/t32/tx_isp_t33_blk.h "$d"/t32/tx_isp_t33_stats.h "$d"/t32/tx_isp_t33_defogpf.h "$d"/t32/tx_isp_t33_afalgo.h \
			"$d"/t32/tx_isp_t33_af.h "$d"/t32/tx_isp_t32_af.h "$d"/t32/tx_isp_t32_awb.h "$T/d/t32/"
		cp "$d"/t32/tx_isp_t33_awbL.h "$d"/t32/tx_isp_t32_tmo.h "$d"/t32/tx_isp_t32_ivdcdrv.c "$d"/t32/tx_isp_t33_lcepf.h \
			"$d"/t32/tx_isp_t32_awbdet.h "$d"/t32/tx_isp_t32_awbc.c "$T/d/t32/"; cp "$d"/t33/tx_isp_t33_awbc.c "$T/d/t33/"
		sed "$e" "$d/$f" > "$T/d/$f"
		cmp -s "$d/$f" "$T/d/$f" && { echo "check_t33_perframe_cost: mutation $m did not apply: $e"; miss=$((miss + 1)); continue; }
		run "$T/d" > /dev/null && { echo "check_t33_perframe_cost: mutation $m NOT detected: $e"; miss=$((miss + 1)); }
	done <<'MUT'
t32/tx_isp_t33_awbL.h|s/return ((const struct t33_aL_u32 \*)(p + off))->v;/{ u32 v; memcpy(\&v, p + off, 4); return v; }/
t32/tx_isp_t33_awbL.h|s/((struct t33_aL_u16 \*)(p + off))->v = (u16)v;/{ u16 x = (u16)v; memcpy(p + off, \&x, 2); }/
t32/tx_isp_t32_tmo.h|s/static inline u32 t32_tmo_rd32(const u8 \*p) { return ((const struct t32_tmo_u32 \*)p)->v; }/static inline u32 t32_tmo_rd32(const u8 *p) { u32 v; memcpy(\&v, p, 4); return v; }/
t32/tx_isp_t32_ivdcdrv.c|s/((struct t32_ivdc_u32 \*)(p + off))->v = v;/memcpy(p + off, \&v, 4);/
t32/tx_isp_t33_lcepf.h|s/dst\[0\] = (u16)(t33_lcepf_st16(src) \& 0x3fff);/dst[0] = (u16)(t32_tp_le16(src) \& 0x3fff);/
t32/tx_isp_t33_lcepf.h|s/c->hist\[i\] = (u16)(t33_lcepf_st16(b + T33_LCEPF_ZONE_HIST_OFF + 2 \* i) \& 0x7fff);/c->hist[i] = (u16)(t32_tp_le16(b + T33_LCEPF_ZONE_HIST_OFF + 2 * i) \& 0x7fff);/
t32/tx_isp_t33_lcepf.h|s/return \*(const t33_lcepf_u16 \*)p;/return (u32)p[0] | (u32)p[1] << 8;/
t32/tx_isp_t32_awbdet.h|s/r = t32_awb_ct_detect_sums_mx(a, d, valid);/r = t32_awb_ct_detect_sums(a, d, valid);/
t33/tx_isp_t33_awbc.c|s/t32_awb_sums_mx_selftest(ai.a.par, p, s, ctd, awbc_mxu_begin, awbc_mxu_end);/1;/
t32/tx_isp_t32_awbc.c|s/t32_awb_sums_mx_selftest(ai.a.par, p, s, ctd, b, e);/1;/
t33/tx_isp_t33_awbc.c|s/^static unsigned int awb_mxu = 1;/static unsigned int awb_mxu;/
t32/tx_isp_t32_stats.h|s/^#define T32_LE_WORDS 1/#define T32_LE_WORDS_OFF 1/
t32/tx_isp_t32_stats.h|s/memcpy(dst, src, n);	/for (; n; n--) *dst++ = *src++;	/
t32/tx_isp_t33_blk.h|s/return ((const struct t33_le_u32 \*)p)->v;/return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;/
t32/tx_isp_t33_defogpf.h|s/return ((const struct t33_dpf_w \*)(p))->v;/return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;/
t32/tx_isp_t32_awb.h|s/return ((const struct t32_awb_u32_w \*)(raw + off))->v;/return raw[off];/
MUT
	echo "check_t33_perframe_cost: $((m - miss))/$m mutations detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t33_perframe_cost: OK"
exit $fail
