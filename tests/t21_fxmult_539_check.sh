#!/bin/sh
# t21_fxmult_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator tr-t21b-1222)
# The OEM-layer L_fix_point_mult2_64 / L_fix_point_mult3_64 / L_tisp_math_exp2 / L_JZ_Isp_Ae_Dg2reg are readable C
# (vendor tx-isp-t21.ko 0xbf14 / 0xc0b0 / 0xb940 / 0x29760). Source guard (always): the stock split multiply (mask
# ~0 >> ((64 - q) & 63), shifts & 63), mult3 = mult2(mult2), the exp2 table / interpolation, the Dg2reg packing.
# Oracle (T21_OEM_KO + T21_RECOVERED_O + unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t21_fxmult.py,
# 0 mismatches, all vendor instructions of the four functions run. --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_fxmult.py
guard() {
	python3 - "$1" <<'PY'
import sys
s = open(sys.argv[1]).read(); bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.index(sig); return s[a:s.index("\n}\n", a)]
need = {
 "static uint64_t t21_fix_point_mult2_64(uint32_t q, uint64_t x, uint64_t y)\n{": (
   "uint64_t mask = ~0ULL >> ((64 - q) & 63);", "uint64_t x_int = x >> (q & 63), x_frac = x & mask;",
   "uint64_t y_int = y >> (q & 63), y_frac = y & mask;",
   "return ((x_int * y_int) << (q & 63)) + x_int * y_frac + x_frac * y_int +\n\t       ((x_frac * y_frac) >> (q & 63));"),
 "static uint64_t L_fix_point_mult2_64(uint32_t q, uint32_t unused_a1, uint32_t x_lo, uint32_t x_hi, uint32_t caller_sp)\n{": (
   "return t21_fix_point_mult2_64(q, (uint64_t)x_hi << 32 | x_lo, (uint64_t)arg[5] << 32 | arg[4]);",),
 "static uint64_t L_fix_point_mult3_64(uint32_t q, uint32_t unused_a1, uint32_t x_lo, uint32_t x_hi, uint32_t caller_sp)\n{": (
   "xy = t21_fix_point_mult2_64(q, (uint64_t)x_hi << 32 | x_lo, (uint64_t)arg[5] << 32 | arg[4]);",
   "return t21_fix_point_mult2_64(q, xy, (uint64_t)arg[7] << 32 | arg[6]);"),
 "static uint64_t L_tisp_math_exp2(uint32_t x, uint32_t q_in, uint32_t out_shift_in, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "const uint32_t *tab = (const uint32_t *)(oem_rodata + 1632);", "uint32_t q = q_in & 0xff, out_shift = out_shift_in & 0xff;",
   "shift = 30 - (x >> (q & 31)) - out_shift;", "if (q < 6) {", "idx = frac << ((5 - q) & 31);",
   "val = lo + (uint32_t)((uint64_t)(tab[idx + 1] - lo) * (frac & ((1u << (sh & 31)) - 1)) >> (sh & 63));",
   "return (uint64_t)30 << 32 | val >> (shift & 31);"),
 "static uint64_t L_JZ_Isp_Ae_Dg2reg(uint32_t q, uint32_t reg_va, uint32_t dg, uint32_t gain_va, uint32_t unused_csp)\n{": (
   "g0 = (uint32_t)L_fix_point_mult2_32(q, gain[0], dg, gain_va, 0);", "g1 = (uint32_t)L_fix_point_mult2_32(q, gain[1], dg, gain_va, 0);",
   "reg[0] = dg << 16 | (g0 & 0x7fffffff);", "reg[1] = g1 << 16 | (dg & 0x7fffffff);"),
}
for sig, toks in need.items():
    b = body(sig)
    for t in toks:
        if b and t not in b: bad.append("%s lost: %s" % (sig.split("(")[0], t))
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/uint64_t mask = ~0ULL >> ((64 - q) \& 63);/uint64_t mask = ~0ULL >> (64 - q);/' \
		's/((x_frac \* y_frac) >> (q \& 63));/((x_frac * y_frac) >> q);/' \
		's/return t21_fix_point_mult2_64(q, xy, (uint64_t)arg\[7\] << 32 | arg\[6\]);/return t21_fix_point_mult2_64(q, xy, (uint64_t)arg[6] << 32 | arg[7]);/' \
		's/\tif (q < 6) {/\tif (q <= 6) {/' \
		's/reg\[1\] = g1 << 16 | (dg \& 0x7fffffff);/reg[1] = g1 << 16 | dg;/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_fxmult_539_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "t21_fxmult_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_fxmult_539_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_fxmult_539_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"; exit 0
fi
r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --n 2000 --seed 539 | tail -1); echo "$r"
case "$r" in *" 0 mismatches; model mismatches 0;"*"fix_point_mult2_64 103/103, fix_point_mult3_64 29/29, tisp_math_exp2 57/57, JZ_Isp_Ae_Dg2reg 40/40"*) ;; *) echo "t21_fxmult_539_check: FAIL"; exit 1;; esac
echo "t21_fxmult_539_check: ok"
