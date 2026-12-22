#!/bin/sh
# check_t40_return_paths_1559.sh [--mutate] [driver/t40/tx_isp_t40_recovered.c]   (Lu-Fi/openimp #1559)
# tx_isp_core_probe: the failed first kmalloc must return -ENOMEM (stock: s3 = -12, common exit returns s3), vendor
# b311092b 0x7ae98; ispcore_core_ops_init: label 0x80 must fall into the common exit 0x84 (return s2), vendor
# 0x7a1c8.  The lift returned v0 on both.  --mutate: the old lines must each make the check fail.
H=$(cd "$(dirname "$0")" && pwd)
mut=0; [ "${1:-}" = --mutate ] && { mut=1; shift; }
F=${1:-$H/../driver/t40/tx_isp_t40_recovered.c}
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
bad = []
p = s.find('\nint tx_isp_core_probe(struct platform_device *pdev)\n{')
q = s.find('\n}\n', p)
body = s[p:q]
m = re.search(r'\n    if \(core == 0\) \{\n(.*?)\n    \}\n', body, re.S)
if not m or not re.search(r'isp_printf\(.*\);\n\s*return -ENOMEM;', m.group(1)):
    bad.append('tx_isp_core_probe: the kmalloc-fail path does not return -ENOMEM (vendor 0x7ae98: li s3,-12)')
m = re.search(r'\nint64_t ispcore_core_ops_init\(uintptr_t a0, uintptr_t a1\)\n\{\n(.*?)\n    input = arg\[1\];.*?\n    if \(state\[input\] == 1\)\n        return 0;\n', s, re.S)   # readable C since openimp #539
if not m or m.group(1).count('return (uint32_t)-22;') != 2:
    bad.append('ispcore_core_ops_init: label 0x80 does not fall into the v0 = s2 exit (vendor 0x7a1c8)')
for b in bad: print('FAIL ' + b)
sys.exit(1 if bad else 0)
PY
}
if [ $mut = 0 ]; then
	check "$F" && echo "check_t40_return_paths_1559: ok"; exit $?
fi
check "$F" >/dev/null || { echo "check_t40_return_paths_1559: base red"; exit 1; }
T=$(mktemp); trap 'rm -f "$T"' EXIT
n=0
for e in 's/^        return -ENOMEM;   \/\* the lift returned.*$/        return (int)isp_printf(2, t40_pf_104, t40_pf_105, 3709, t40_pf_105, 3709);/' 's/^    if (state\[input\] == 1)$/    if (state[input] == 7)/'; do
	sed "$e" "$F" > "$T"
	cmp -s "$T" "$F" && { echo "check_t40_return_paths_1559: mutant did not apply: $e"; exit 1; }
	check "$T" >/dev/null && { echo "check_t40_return_paths_1559: mutant survived: $e"; exit 1; }
	n=$((n + 1))
done
echo "check_t40_return_paths_1559: $n mutants killed"
