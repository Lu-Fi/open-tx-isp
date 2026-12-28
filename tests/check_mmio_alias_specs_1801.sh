#!/bin/sh
# check_mmio_alias_specs_1801.sh [--mutate]   (Lu-Fi/openimp#1801)
# Source guard: every function of the oracle-proven T21/T30/T31/T41 units with a KSEG1 CPM literal (0xb00xxxxx = physical
# 0x100xxxxx, where ko_emu loads the module image) either has a hand spec tools/ko_emu/hand_<soc>/<fn>.spec with a
# 'MAP 0x100xxxxx 4 ..' window on that word, or is listed in ALLOW below with the reason it is not a binary-oracle target.
# (The harness itself fails any run that still reads such a word without a window: tests/check_binoracle_alias_1801.sh.)
# --mutate: dropping a MAP line / adding an unlisted KSEG1 function must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
guard() {
	python3 - "$1" "$2" <<'PY'
import glob, os, re, sys
root, hd = sys.argv[1], sys.argv[2]; bad = []
# (soc, function) -> reason it has no oracle spec
ALLOW = {("t23", "regtrace_t23_isp_block_reset_run"): "T23 session reset, no vendor-named oracle target (source guard check_t23_isp_block_reset.sh)",
         ("t31", "t31_awb_selftest_workfn"): "own self test, no vendor function",
         ("t41", "t41_proc_ivdc_writel"): "own proc handler, vendor proc_ivdc_writel host-tested (check_t41_procfs_1103.sh)",
         ("t41", "t41_ivdc_reset_finish"): "own recovery (#2598), no vendor function; SRBC has its own page in oracle_t41_ivdc_init.py",
         ("t31", "?"): "tx_isp_reset.c: unused #define TX_ISP_RESET_REG, no code reads it",
         ("t23", "t23_msca_d050_write"): "the literal sits in a comment of the function",
         ("t30", "tx_isp_vic_start"): "0xb30b0000 = ISP/mscaler block, not the CPM window"}
fdef = re.compile(r'^[A-Za-z_][^\n;{}()=]*?\b(\w+)\([^;{}]*\)\s*\n\{', re.M)
lit = re.compile(r'0x[bB]00([0-9a-fA-F]{5})(?![0-9a-fA-F])')
for soc in ("t21", "t30", "t31", "t41", "t23"):
    for f in sorted(glob.glob("%s/driver/%s/*.c" % (root, soc))):
        s = open(f, errors="replace").read()
        defs = [(m.start(), m.group(1)) for m in fdef.finditer(s)]
        seen = {}
        for m in lit.finditer(s):
            ls = s.rfind("\n", 0, m.start()) + 1
            if re.match(r'\s*(/?\*|//)', s[ls:m.start()]):
                continue                                # comment line
            fn = "?"
            for p, n in defs:
                if p <= m.start(): fn = n
                else: break
            seen.setdefault(fn, set()).add(m.group(1).lower())
        for fn, words in seen.items():
            if (soc, fn) in ALLOW:
                continue
            sp = "%s/hand_%s/%s.spec" % (hd, soc, fn)
            if soc == "t21" and not os.path.isdir("%s/hand_t21" % hd):
                continue                                # T21: tests/t21_trao_539_check.sh owns it
            try: spec = open(sp).read()
            except OSError: bad.append("%s %s: KSEG1 word 0xb00%s but no %s" % (soc, fn, sorted(words)[0], os.path.relpath(sp, root))); continue
            for w in sorted(words):
                if not re.search(r'^MAP 0x100%s 4 ' % w, spec, re.M):
                    bad.append("%s %s: no 'MAP 0x100%s 4 ..' line in %s" % (soc, fn, w, os.path.relpath(sp, root)))
if bad: print("\n".join(bad)); sys.exit(1)
PY
}
guard "$H/.." "$H/../tools/ko_emu" || { echo "check_mmio_alias_specs_1801: FAIL"; exit 1; }
echo "check_mmio_alias_specs_1801: OK"
[ "$1" = --mutate ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; n=0; k=0
for f in t30 t31 t41; do
	n=$((n + 1)); rm -rf "$T/ko"; cp -r "$H/../tools/ko_emu" "$T/ko"; sed -i '/^MAP /d' "$T/ko/hand_$f/private_reset_tx_isp_module.spec"
	if guard "$H/.." "$T/ko" > /dev/null 2>&1; then echo "mutant $n survived: no MAP in hand_$f"; exit 1; fi; k=$((k + 1))
done
n=$((n + 1)); rm -rf "$T/ko"; cp -r "$H/../tools/ko_emu" "$T/ko"; sed -i 's/^MAP 0x100000c4 4/MAP 0x100000c8 4/' "$T/ko/hand_t31/private_reset_tx_isp_module.spec"
if guard "$H/.." "$T/ko" > /dev/null 2>&1; then echo "mutant $n survived: window on another word"; exit 1; fi; k=$((k + 1))
n=$((n + 1)); rm -rf "$T/r"; mkdir -p "$T/r/driver/t30"; cp -r "$H/../driver/t30/." "$T/r/driver/t30/"
printf 'int new_cpm_poke(void)\n{\n\treturn *(volatile unsigned *)0xb0000034;\n}\n' >> "$T/r/driver/t30/tx_isp_t30_recovered.c"
if guard "$T/r" "$H/../tools/ko_emu" > /dev/null 2>&1; then echo "mutant $n survived: new KSEG1 function without spec"; exit 1; fi; k=$((k + 1))
echo "check_mmio_alias_specs_1801: $k/$n mutants killed"
