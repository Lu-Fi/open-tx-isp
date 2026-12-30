#!/bin/sh
# openimp #1440: the vendor T21 Tiziano_defog_fpga (tx-isp-t21.ko 0x15bb0) reads s4 in the first block before it writes
# it (it sees the caller's s4 = %hi(defog_block_air_light_g), tiziano_defog_algorithm 0x25320) and frame word 188 at
# 0x162f4 / 0x160cc before it is written.  Our lift starts r_s4 at 0 and keeps a static frame; the deep oracle
# (tools/ko_emu/oracle_t21_adr_deep.py) gives the vendor the same s4 = 0 behind its prologue save and zeroes both
# frames at entry.  Source guard (always): the readable rewrite (openimp #539) keeps s4 = 0 and frame word 188 = 0 at entry, the oracle keeps both harness fixes.
# Oracle (T21_OEM_KO + T21_RECOVERED_O + T21_IQ_BIN = jxf23.bin + python3 unicorn/pyelftools, else SKIP): the
# #1440 repro state is equal, and it differs when the vendor starts with another word than 0 (POISON, openimp #1491).  --mutate: the guard must fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_adr_deep.py
guard() {
	python3 - "$1" "$ORA" <<'PY'
import sys
s = open(sys.argv[1]).read(); o = open(sys.argv[2]).read()
a = s.index("static uint64_t L_Tiziano_defog_fpga(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t caller_sp)\n{")
f = s[a:s.index("\n}\n", a)]
bad = []
if "\tint32_t size, s4 = 0, i, k;\n" not in f: bad.append("L_Tiziano_defog_fpga no longer starts s4 at 0")
if "\tint32_t fall_val = 0;" not in f: bad.append("L_Tiziano_defog_fpga no longer starts frame word 188 (fall_val) at 0")
if 'UREG = {"Tiziano_defog_fpga": ((0x15bf4 - 0x15bb0, UC_MIPS_REG_S4),)}' not in o: bad.append("oracle: s4 harness fix gone")
if "V.write(f, bytes(fs))" not in o or "O.write(f[0], bytes(f[1]))" not in o: bad.append("oracle: frame zeroing gone")
# openimp #1482: a same-unit trap that zeroes v1 broke every prep of our side (IPA-RA keeps live values in v1)
if "e.set_reg(UC_MIPS_REG_V1, 0)" in o: bad.append("oracle: a trap clobbers v1 again")
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT
	k=0
	for e in 's/^\tint32_t size, s4 = 0, i, k;$/\tint32_t size, s4 = 1, i, k;/' 's/^\tint32_t fall_val = 0;/\tstatic int32_t fall_val;/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_defog_uninit_1440_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "t21_defog_uninit_1440_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_defog_uninit_1440_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "${T21_IQ_BIN:-}" ] ||
	! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_defog_uninit_1440_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / T21_IQ_BIN / unicorn missing)"
	exit 0
fi
run() { ONLY=11 python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" tiziano_defog_algorithm --n 12 --seed 18871 --bin "$T21_IQ_BIN" --show 0 | tail -1; }
r=$(run); echo "$r"
case "$r" in *" 0 mismatches"*) ;; *) echo "t21_defog_uninit_1440_check: FAIL (repro state differs)"; exit 1;; esac
# openimp #1491: the old-harness check (NOSREG=1 NOZERO=1 must differ) went blind when the readable rewrite started both
# at 0.  Instead the vendor gets another word than 0 in s4 alone, then in its frame alone: the state must differ.
for h in NOZERO NOSREG; do
	r=$(export POISON=0x5a5a5a5a $h=1; run)
	case "$r" in *" 1 mismatches"*) ;; *) echo "t21_defog_uninit_1440_check: FAIL (blind: POISON with $h=1: $r)"; exit 1;; esac
done
echo "t21_defog_uninit_1440_check: ok"
