#!/bin/sh
# check_t21_adr_dispatch_1482.sh   (Lu-Fi/openimp#1482, T21 per-frame ADR / defog cost)
# The lifted T21 ADR / defog curve code was 1.19x / 1.23x the vendor instructions per frame after #1481. Causes:
#  - every register call (jalr) in L_Tiziano_adr_fpga / L_Tiziano_defog_fpga went through L_dispatch (call, guard,
#    hash-cache load, second indirect call); tisp_adr_process's system_reg_write call is no lifted function and
#    walked the whole L_dispatch compare chain (~480 insns, 20 calls per frame);
#  - L_subsection_map filled and re-read a 2 KiB distance table (plus a memset) ~17 times per frame.
# Source guard (always): those calls use L_dispatch_adr (compile-time direct calls) or, in the readable
# L_Tiziano_adr_fpga (#539), plain C calls, L_dispatch_adr knows
# system_reg_write, L_subsection_map has no distance table / memset.  Objects (optional, T21_RECOVERED_O =
# tx_isp_t21_recovered.o of this tree, Kbuild flags): L_Tiziano_adr_fpga / L_Tiziano_defog_fpga have no relocation to
# L_dispatch.  Cost (optional, T21_OEM_KO + T21_RECOVERED_O + T21_IQ_BIN + unicorn, ~5 min): the deep oracle
# (tools/ko_emu/oracle_t21_adr_deep.py) compares > 0 states, 0 mismatches, ours/vendor instructions <= 1.10 for
# tisp_adr_process and tisp_defog_process.  --mutate: every source mutant must be reported.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_adr_deep.py
guard() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); bad = []
def body(name):
    m = re.search(r"\n(static [^\n]*\b%s\(uint32_t [^\n]*\n\{\n)" % re.escape(name), s)
    if not m: bad.append("%s not found" % name); return ""
    a = m.start(1); return s[a:s.index("\n}\n", a)]
for f in ("L_Tiziano_adr_fpga",):
    b = body(f)
    if re.search(r"[^_A-Za-z]L_dispatch\(", b): bad.append("%s calls L_dispatch() (hash cache / compare chain per call)" % f)
    # L_Tiziano_adr_fpga is readable C since #539 (direct calls of its helpers); the lifted ones go through L_dispatch_adr
    if b and f != "L_Tiziano_adr_fpga" and "L_dispatch_adr(r_" not in b: bad.append("%s lost its L_dispatch_adr calls" % f)
    if b and f == "L_Tiziano_adr_fpga" and "L_subsection(" not in b: bad.append("%s lost its direct L_subsection call" % f)
# readable L_Tiziano_defog_fpga (openimp #539): direct helper calls only
fb = s[s.index("static inline int32_t t21_fx_div("):]
fb = fb[:fb.index("\n}\n", fb.index("L_Tiziano_defog_fpga(uint32_t a0"))]
if re.search(r"L_dispatch(_adr|_fx)?\(", fb): bad.append("L_Tiziano_defog_fpga / its helpers call through a dispatcher")
for t in ("L_fix_point_div_32(10,", "L_fix_point_mult2_32(10,", "L_fix_point_add_32(10,"):
    if t not in fb: bad.append("L_Tiziano_defog_fpga without a direct %s call" % t)
# readable L_tisp_adr_process (openimp #539) with t21_adr_regs (#2605): direct system_reg_write calls
p = s[s.index("static uint64_t L_tisp_adr_process(uint32_t p0"):]; p = p[:p.index("\n}\n")]
b = s[s.index("static void t21_adr_regs(void)\n{"):]; b = p + b[:b.index("\n}\n")]
if "\tt21_adr_regs();" not in p: bad.append("L_tisp_adr_process does not write its registers")
if re.search(r"L_dispatch(_adr|_fx)?\(", b): bad.append("L_tisp_adr_process calls through a dispatcher")
if b.count("system_reg_write(") < 10: bad.append("L_tisp_adr_process lost its direct system_reg_write calls")
d = body("L_dispatch_adr")
for t in ("&system_reg_write", "&L_tisp_math_exp2", "&L_subsection", "L_dispatch_fx("):
    if t not in d: bad.append("L_dispatch_adr without %s" % t)
m = body("L_subsection_map")
if re.search(r"\bdist\s*\[", m) or "memset" in m: bad.append("L_subsection_map has a distance table / memset again")
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/^\t\tL_subsection((uint32_t)(uintptr_t)knee_tab\[i\],/\t\tL_dispatch((uint32_t)(uintptr_t)\&L_subsection, (uint32_t)(uintptr_t)knee_tab[i],/' 's/return (int32_t)L_fix_point_div_32(10, /return (int32_t)L_dispatch((uint32_t)(uintptr_t)\&L_fix_point_div_32, 10, /' \
		's/\tsystem_reg_write(0xda8, /\tL_dispatch((uint32_t)(uintptr_t)\&system_reg_write, 0xda8, /' 's/if (fn == (uint32_t)(uintptr_t)\&system_reg_write)/if (0)/' \
		's/^\tconst uint32_t \*arg = (const uint32_t \*)(uintptr_t)caller_sp;$/\tstatic int32_t dist[512];\n&/' 's/^\tt21_adr_regs();$//'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "check_t21_adr_dispatch_1482: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "check_t21_adr_dispatch_1482: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "check_t21_adr_dispatch_1482 --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
echo "check_t21_adr_dispatch_1482: source ok"
if [ -r "${T21_RECOVERED_O:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	python3 - "$T21_RECOVERED_O" <<'PY'
import sys
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
e = ELFFile(open(sys.argv[1], "rb")); sy = e.get_section_by_name(".symtab"); bad = []
for f in ("L_Tiziano_adr_fpga", "L_Tiziano_defog_fpga"):
    r = e.get_section_by_name(".rel.text." + f)
    if r is None: bad.append("no .rel.text.%s (build with -ffunction-sections)" % f); continue
    for x in r.iter_relocations():
        s_ = sy.get_symbol(x["r_info_sym"])
        n = e.get_section(s_["st_shndx"]).name if s_["st_info"]["type"] == "STT_SECTION" else s_.name
        if n in ("L_dispatch", ".text.L_dispatch"): bad.append("%s references L_dispatch" % f); break
if bad: sys.exit("check_t21_adr_dispatch_1482: FAIL objects: " + "; ".join(bad))
print("check_t21_adr_dispatch_1482: objects ok")
PY
fi
# openimp #2250: the cost part uses its own tuning bin, not T21_IQ_BIN (that one stays unset in the oracle env for the
# #1440 guard): T21_ADR_IQ_BIN, else jxf23.bin of the pinned ingenic-sdk submodule (vendor T21 jxf23 tuning bin, md5
# d5a7b035, the bin #1482 was measured with).  A present submodule bin with another md5 FAILs (pin bump: re-measure).
JXF23=$H/../external/ingenic-sdk/sensor-iq/t21/jxf23.bin
BIN=${T21_ADR_IQ_BIN:-}
if [ -z "$BIN" ] && [ -r "$JXF23" ]; then
	[ "$(md5sum < "$JXF23" | cut -c1-32)" = d5a7b0353bfa8eb9534d5c55616294da ] ||
		{ echo "check_t21_adr_dispatch_1482: FAIL (submodule jxf23.bin md5 changed: re-measure #1482 with the new bin)"; exit 1; }
	BIN=$JXF23
fi
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "$BIN" ] ||
	! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t21_adr_dispatch_1482: cost SKIP (T21_OEM_KO / T21_RECOVERED_O / jxf23.bin (ingenic-sdk submodule) / unicorn missing)"
	exit 0
fi
echo "check_t21_adr_dispatch_1482: cost bin $BIN"
for f in tisp_adr_process tisp_defog_process; do
	r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" $f --n 24 --seed 1482 --bin "$BIN" --show 0 | grep -E '^insns per equal|^oracle_t21' | cut -c1-240)
	echo "$r" | sed 's/; vendor insns run.*//'
	echo "$r" | grep -q ' 0 mismatches' || { echo "check_t21_adr_dispatch_1482: FAIL ($f mismatches)"; exit 1; }
	q=$(echo "$r" | sed -n 's/^insns per equal case.* ratio \([0-9.]*\)$/\1/p')
	[ -n "$q" ] || { echo "check_t21_adr_dispatch_1482: FAIL ($f: no equal state compared)"; exit 1; }
	python3 -c "import sys; sys.exit(0 if float('$q') <= 1.10 else 1)" ||
		{ echo "check_t21_adr_dispatch_1482: FAIL ($f ours/vendor $q > 1.10)"; exit 1; }
done
echo "check_t21_adr_dispatch_1482: ok"
