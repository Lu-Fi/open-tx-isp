#!/bin/sh
# t21_trc_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator tr-t21c-1222)
# The OEM-layer L_ISPAWBInterpolation1 / 2, L_jz_isp_lsc_interpolate, L_tiziano_defog_get_data,
# L_jz_isp_ccm_parameter_convert, L_tiziano_ae_dn_params_refresh, L_tisp_s_ae_attr and L_jz_isp_ccm_para2reg are
# readable C (vendor tx-isp-t21.ko 0x111a0 / 0x11290 / 0x17684 / 0x24aa8 / 0x1a050 / 0x2db2c / 0x30d68 / 0x1a020).  Source guard (always): the
# key lines of each function.  Oracle (T21_OEM_KO + T21_RECOVERED_O + unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t21_trc.py, 0 mismatches, outputs live (the vendor changes every compared table), all vendor
# instructions of the eight functions run.
# --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_trc.py
guard() {
	python3 - "$1" <<'PY'
import sys
s = open(sys.argv[1]).read(); bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.index(sig); return s[a:s.index("\n}\n", a)]
need = {
 "static __always_inline uint64_t t21_awb_interp(uint32_t q, uint32_t x, uint32_t x0, uint32_t x1,": (
   "uint32_t base = y0 << y_shift;", "uint32_t dx = x - (x0 << (q & 31));", "uint32_t span = (x1 - x0) << (q & 31);",
   "if (y1 < y0) {", "prod = (uint32_t)L_fix_point_mult2_32(q, (y0 - y1) << y_shift, dx, 0, 0);",
   "return (step & ~0xffffffffull) | (uint32_t)(base - (uint32_t)step);",
   "prod = (uint32_t)L_fix_point_mult2_32(q, (y1 - y0) << y_shift, dx, 0, 0);",
   "return (step & ~0xffffffffull) | (uint32_t)(base + (uint32_t)step);"),
 "static __attribute__((optimize(\"O2\"))) uint64_t L_ISPAWBInterpolation1(uint32_t q, uint32_t x, uint32_t x0, uint32_t x1, uint32_t csp)\n{": (
   "return t21_awb_interp(q, x, x0, x1, y[0], y[1], q & 31);",),
 "static __attribute__((optimize(\"O2\"))) uint64_t L_ISPAWBInterpolation2(uint32_t q, uint32_t x, uint32_t x0, uint32_t x1, uint32_t csp)\n{": (
   "return t21_awb_interp(q, x, x0, x1, y[0], y[1], 0);",),
 "static inline uint32_t t21_lsc_divu(uint32_t num, uint32_t span)\n{": ("return span ? num / span : num;",),
 "static uint64_t L_jz_isp_lsc_interpolate(uint32_t x, uint32_t x1, uint32_t x0, uint32_t hi, uint32_t caller_sp)\n{": (
   "uint32_t span = x1 - x0, pos = x - x0;",
   "uint32_t q_hi = t21_lsc_divu((lo >> 8) * span + ((hi >> 8) - (lo >> 8)) * pos, span);",
   "uint32_t q_lo = t21_lsc_divu((lo & 0xff) * span + ((hi & 0xff) - (lo & 0xff)) * pos, span);",
   "return ((uint64_t)q_lo << 32) | (q_hi << 8 | q_lo);"),
 "static uint64_t L_tiziano_defog_get_data(uint32_t src, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)\n{": (
   "for (i = 0; i < 200; i++, w += 4) {", "idx = i / 20 + (i % 20) * 10;", "b[idx] = w[0] & 0x1fffff;",
   "g[idx] = (w[1] & 0x3ff) << 11 | w[0] >> 21;", "r[idx] = (w[1] >> 10) & 0x1fffff;",
   "y[idx] = (w[1] >> 31) << 20 | w[3] >> 12;", "detail[idx] = w[2] & 0x1fffff;",
   "variance[idx] = (w[3] & 0xfff) << 11 | w[2] >> 21;",
   "return ((uint64_t)i << 32) | (uint32_t)(uintptr_t)&variance[idx];"),
 "static uint64_t L_jz_isp_ccm_parameter_convert(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{": (
   "L_jz_isp_ccm_reg2par((uint32_t)(uintptr_t)_ccm_a_parameter, (uint32_t)(uintptr_t)tiziano_ccm_a_linear,",
   "L_jz_isp_ccm_reg2par((uint32_t)(uintptr_t)_ccm_t_parameter, (uint32_t)(uintptr_t)tiziano_ccm_t_linear,",
   "return L_jz_isp_ccm_reg2par((uint32_t)(uintptr_t)_ccm_d_parameter, (uint32_t)(uintptr_t)tiziano_ccm_d_linear,"),
 "static uint64_t L_jz_isp_ccm_para2reg(uint32_t reg_va, uint32_t par_va, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "for (i = 0; i < 9; i++) {", "if ((int32_t)v < 0)", "v &= 0x3fff;", "reg[i] = v;", "return (uint64_t)v << 32 | 36;"),
 "static uint64_t L_tiziano_ae_dn_params_refresh(uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t caller_sp)\n{": (
   "*(uint32_t *)(void *)&ftune = 1;", "*(uint32_t *)(void *)&ae_dn_refresh_flag = 1;",
   "L_tiziano_ae_params_refresh(p0, p1, p2, p3, frame_base);",
   "((uint32_t *)(void *)tisp_ae_ctrls)[8] = ((const uint32_t *)(void *)_exp_parameter)[4];",
   "return L_tiziano_ae_set_hardware_param(p0, p1, p2, p3, frame_base) & ~0xffffffffull;"),
 "static uint64_t L_tisp_s_ae_attr(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{": (
   "attr[0] = r_a0; attr[1] = r_a1; attr[2] = r_a2; attr[3] = r_a3;", "rec[3] = attr[0];", "rec[13] = attr[12];",
   "return L_tisp_ae_manual_set(rec[0], rec[1], rec[2], rec[3], (uint32_t)(uintptr_t)rec) & ~0xffffffffull;"),
}
for sig, lines in need.items():
    b = body(sig)
    for l in lines:
        if l not in b: bad.append("%s: missing %r" % (sig.split("(")[0][-40:], l))
    if b and "goto " in b: bad.append(sig.split("(")[0][-40:] + ": goto (lifted code back?)")
if bad: print("\n".join(bad)); sys.exit(1)
PY
}
# openimp #1696: sensor_get_normal_fps of T21 = vendor Q8 formula, masked (andi in the jr delay slot)
fps_guard() {
	python3 - "$1" "$2" <<'PY'
import sys
s = open(sys.argv[1]).read(); sig = "sensor_get_normal_fps(void)\n{"
a = s.find(sig); b = s[a:s.find("\n}\n", a)] if a >= 0 else ""
ok = "return (((num / den) << 8) + (((num % den) << 8) / den)) & 0xffff;" in b and "if (!den)" in b and "triage stub" not in b
if not ok: print("t21_trc_539_check: %s sensor_get_normal_fps is not the vendor formula (#1696)" % sys.argv[2]); sys.exit(1)
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/return t21_awb_interp(q, x, x0, x1, y\[0\], y\[1\], 0);/return t21_awb_interp(q, x, x0, x1, y[1], y[0], 0);/' \
		's/return t21_awb_interp(q, x, x0, x1, y\[0\], y\[1\], q \& 31);/return t21_awb_interp(q, x, x0, x1, y[0], y[1], 0);/' \
		's/return span ? num \/ span : num;/return span ? num \/ span : 0;/' \
		's/((hi \& 0xff) - (lo \& 0xff))/((hi \& 0xff) - (lo \& 0x7f))/' \
		's/idx = i \/ 20 + (i % 20) \* 10;/idx = i % 20 + (i \/ 20) * 10;/' \
		's/y\[idx\] = (w\[1\] >> 31) << 20 | w\[3\] >> 12;/y[idx] = (w[1] >> 31) << 21 | w[3] >> 12;/' \
		's/_exp_parameter)\[4\];/_exp_parameter)[5];/' \
		's/rec\[13\] = attr\[12\];/rec[13] = attr[13];/' \
		's/\t\t\tv \&= 0x3fff;/\t\t\tv \&= 0x1fff;/' \
		'0,/_ccm_t_parameter, (uint32_t)(uintptr_t)tiziano_ccm_t_linear/s//_ccm_a_parameter, (uint32_t)(uintptr_t)tiziano_ccm_t_linear/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_trc_539_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc >/dev/null 2>&1; then echo "t21_trc_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	for f in t21/tx_isp_t21_recovered.c; do
		k=$((k + 1)); sed 's/return (((num \/ den) << 8) + (((num % den) << 8) \/ den)) \& 0xffff;/return (((num % den) << 8) + (((num % den) << 8) \/ den)) \& 0xffff;/' "$H/../driver/$f" > $T/m.c
		cmp -s "$H/../driver/$f" $T/m.c && { echo "t21_trc_539_check: mutation $k not applied"; exit 1; }
		if fps_guard $T/m.c $f >/dev/null 2>&1; then echo "t21_trc_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_trc_539_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
fps_guard "$H/../driver/t21/tx_isp_t21_recovered.c" T21
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_trc_539_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"; exit 0
fi
r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --n 1000 --seed 539 | tail -1); echo "$r"
case "$r" in *" 0 mismatches {}; outputs live;"*"ISPAWBInterpolation1 60/60, ISPAWBInterpolation2 55/55, jz_isp_lsc_interpolate 24/24, tiziano_defog_get_data 68/68, jz_isp_ccm_parameter_convert 24/24, tiziano_ae_dn_params_refresh 23/23, tisp_s_ae_attr 31/31, jz_isp_ccm_para2reg 12/12"*) ;; *) echo "t21_trc_539_check: FAIL"; exit 1;; esac
echo "t21_trc_539_check: ok"
