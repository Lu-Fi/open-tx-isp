#!/bin/sh
# openimp #1524: T23 tiziano_awb_set_lum_th_freq (stock @0x1ff78, day/night refresh via tiziano_awb_set_hardware_param)
# took its mean from the core.c copy of tisp_ae_mean_update, which divides by _ae_reg +8 that nothing in core.c
# writes (divu by 0 -> undefined 0xb038).  Fixed (user OK 2026-12-19, beyond vendor): it runs the live twin
# t23x_awb_set_lum_th_freq (running AE objects oem__ae_reg, no write without a running AE or with a 0 divisor) with
# local IRQs off (the twin takes IRQ-side spinlocks); the dead tisp_ae_mean_update copy is gone.
# Value proof of the twin vs the stock function: tests/t23_awb_lum_oracle.sh.  --mutate: every mutant must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
GLUE=../driver/t23/tx_isp_t23_ae_oem_glue.inc
AWB=../driver/t23/tx_isp_t23_awb_runtime.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" "$2" "$3" <<'PY'
import re, sys
src, glue, awb = (open(p).read() for p in sys.argv[1:4])
def body(s, head, name):
    a = s.find(head)
    if a < 0: sys.exit("FAIL: %s not found" % name)
    return re.sub(r'/\*.*?\*/', '', s[a:s.index('\n}\n', a)], flags=re.S)
bad = []
f = body(src, 'int32_t tiziano_awb_set_lum_th_freq(void)\n{', 'tiziano_awb_set_lum_th_freq')
if not re.search(r'local_irq_save\(flags\);\s*t23x_awb_set_lum_th_freq\(\);\s*local_irq_restore\(flags\);\s*return 0;', f):
    bad.append('lum_th_freq: not the live twin under local_irq_save, return 0')
if re.search(r'tisp_ae_mean_update|/|system_reg_write', f): bad.append('lum_th_freq: own mean/divide/write left')
if re.search(r'\btisp_ae_mean_update\b', re.sub(r'/\*.*?\*/', '', src, flags=re.S)): bad.append('core.c: dead tisp_ae_mean_update copy left')
f = body(awb, 'static noinline void t23x_awb_set_lum_th_freq(void)\n{', 't23x_awb_set_lum_th_freq')
if not re.search(r'!t23x_awb_lum_par_valid \|\|\s*!t23_aelift_mean_update\(&mean, &scale\)\) \{\s*spin_unlock\(&t23x_awb_lum_lock\);\s*return;', f):
    bad.append('twin: writes without a running AE / valid bank')
f = body(glue, 'static noinline bool t23_aelift_mean_update(uint32_t *mean, uint32_t *scale)\n{', 't23_aelift_mean_update')
if not re.search(r'if \(!regtrace_t23_source_ae_oem \|\| !t23_aelift_ready\)\s*return false;', f): bad.append('mean: runs without the AE')
if not re.search(r'if \(!div \|\| !rows \|\| !cols', f): bad.append('mean: no 0-divisor / empty grid guard')
if not re.search(r'div = \*\(const uint32_t \*\)\(oem__ae_reg \+ 8\);', f): bad.append('mean: divisor not oem__ae_reg +8')
for b in bad: print('FAIL:', b)
sys.exit(1 if bad else 0)
PY
}
mut() { # name file python-expr-on-s
	cp $SRC $T/c; cp $GLUE $T/g; cp $AWB $T/a
	python3 - "$T/$2" "$3" <<'PY'
import sys
p, e = sys.argv[1], sys.argv[2]; s = open(p).read(); n = eval(e)
if n == s: sys.exit("mutant did not apply")
open(p, 'w').write(n)
PY
	if check $T/c $T/g $T/a >/dev/null; then echo "MUTANT SURVIVED: $1"; exit 1; fi
	echo "mutant killed: $1"; nk=$((nk + 1))
}
check $SRC $GLUE $AWB || exit 1
echo "t23 awb lum_th_freq #1524: OK"
[ "$1" = --mutate ] || exit 0
nk=0
mut no_irq_off c 's.replace("    local_irq_save(flags);\n    t23x_awb_set_lum_th_freq();", "    t23x_awb_set_lum_th_freq();", 1)'
mut ret1 c 's.replace("    local_irq_restore(flags);\n    return 0;", "    local_irq_restore(flags);\n    return 1;", 1)'
mut old_call c 's.replace("    t23x_awb_set_lum_th_freq();\n    local_irq_restore", "    tisp_ae_mean_update(0, 0);\n    local_irq_restore", 1)'
mut dead_copy c 's + "\nint32_t tisp_ae_mean_update(uintptr_t ctx, uintptr_t value)\n{\n    return 0;\n}\n"'
mut twin_no_ae a 's.replace("!t23x_awb_lum_par_valid ||\n        !t23_aelift_mean_update(&mean, &scale)) {", "!t23x_awb_lum_par_valid) {\n        t23_aelift_mean_update(&mean, &scale);", 1)'
mut mean_no_div g 's.replace("if (!div || !rows || !cols", "if (!rows || !cols", 1)'
mut mean_no_ae g 's.replace("bool any = false;\n\n\tif (!regtrace_t23_source_ae_oem || !t23_aelift_ready)\n\t\treturn false;", "bool any = false;\n", 1)'
mut mean_reg g 's.replace("div = *(const uint32_t *)(oem__ae_reg + 8);", "div = *(const uint32_t *)(_ae_reg + 8);", 1)'
# the old source (before #1524) must fail
git show 90ea4c647:driver/t23/tx_isp_t23_core.c > $T/old 2>/dev/null && {
	if check $T/old $GLUE $AWB >/dev/null; then echo "OLD SOURCE PASSED"; exit 1; fi; echo "old source rejected"; }
echo "t23 awb lum_th_freq #1524 mutants: all killed"
echo "t23_awb_lum_1524: $nk/$nk source mutations killed"
