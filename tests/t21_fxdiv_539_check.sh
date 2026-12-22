#!/bin/sh
# t21_fxdiv_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator 2026-12-22)
# The OEM-layer L_fix_point_div / L_fix_point_div_64 are readable C (one shared t21_fix_point_div, vendor tx-isp-t21.ko
# 0xbcf0 / 0xc124 = the same code). Source guard (always): both entries use the shared helper, the helper keeps the
# stock shift-and-subtract (strict '>' compare, exact-remainder exit, shifts & 63). Oracle (T21_OEM_KO +
# T21_RECOVERED_O + unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t21_fxdiv.py, 4000 cases, 0 mismatches,
# all 96 vendor instructions of both functions run. --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_fxdiv.py
guard() {
	python3 - "$1" <<'PY'
import sys
s = open(sys.argv[1]).read(); bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.index(sig); return s[a:s.index("\n}\n", a)]
h = body("static uint64_t t21_fix_point_div(uint32_t q, uint64_t a, uint64_t b)\n{")
for t in ("uint64_t d = div64_u64(a, b), rem = a - d * b, frac = 0;", "if (rem > b) {", "} else if (rem == b) {",
          "frac = (frac | 1) << ((q - 1 - i) & 63);", "return d << (q & 63) | frac;"):
    if t not in h: bad.append("t21_fix_point_div lost: " + t)
for f in ("L_fix_point_div", "L_fix_point_div_64"):
    b = body("static uint64_t %s(uint32_t q, uint32_t unused_a1, uint32_t a_lo, uint32_t a_hi, uint32_t caller_sp)\n{" % f)
    if "return t21_fix_point_div(q, (uint64_t)a_hi << 32 | a_lo, (uint64_t)arg[5] << 32 | arg[4]);" not in b:
        bad.append("%s does not call t21_fix_point_div with a = a2:a3, b = stack words 4 / 5" % f)
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/\t\tif (rem > b) {/\t\tif (rem >= b) {/' 's/return d << (q \& 63) | frac;/return d << q | frac;/' \
		's/(uint64_t)arg\[5\] << 32 | arg\[4\]);/(uint64_t)arg[4] << 32 | arg[5]);/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_fxdiv_539_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "t21_fxdiv_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_fxdiv_539_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_fxdiv_539_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"; exit 0
fi
r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --n 4000 --seed 539 | tail -1); echo "$r"
case "$r" in *" 0 mismatches; model mismatches 0;"*"fix_point_div 96/96, fix_point_div_64 96/96"*) ;; *) echo "t21_fxdiv_539_check: FAIL"; exit 1;; esac
echo "t21_fxdiv_539_check: ok"
