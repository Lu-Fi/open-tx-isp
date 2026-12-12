#!/bin/sh
# check_t23_oem_strings_1412.sh [driver/t23]   (openimp #1412, cross-SoC from #1373)
#
# T23 OEM layers (tx_isp_t23_adr_oem.inc, tx_isp_t23_ae_oem.inc, lifted from
# the vendor tx-isp-t23.ko): the lifter removed the isp_printf calls (the jalr
# became 'r_v0 = 0;') and left one-byte placeholder formats, so the vendor
# warnings never printed.
#  - no oem__LC / oemd__LC placeholder left,
#  - every oem(d)_str_<off> is defined once with a non-empty string and used,
#  - a table entry { 0xe000000 + off, size, oem(d)_str_<off> } has size = length + 1,
#  - no lifted isp_printf site (format in a1, isp_printf address in v0, level
#    in a0) ends in 'r_v0 = 0;' instead of the call.
# Exit 0 = ok, 1 = violation.
d=${1:-$(dirname "$0")/../driver/t23}
fail=0
for f in "$d/tx_isp_t23_adr_oem.inc" "$d/tx_isp_t23_ae_oem.inc"; do
	[ -f "$f" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
	n=$(grep -c 'oemd*__LC[0-9]' "$f"); [ "$n" -eq 0 ] || { echo "check_t23_oem_strings_1412: $f: $n placeholder references left"; fail=1; }
	python3 - "$f" <<'PY' || fail=1
import re, sys
s = open(sys.argv[1]).read(); L = s.split('\n'); bad = 0
defs = dict(re.findall(r'^static const char (oemd?_str_[0-9a-f]+)\[\] __aligned\(4\) = "((?:[^"\\]|\\.)*)";$', s, re.M))
def clen(c): return len(bytes(c, 'latin1').decode('unicode_escape'))
for name, text in defs.items():
    if not text: print("check_t23_oem_strings_1412: %s empty" % name); bad = 1
    if len(re.findall(r'\b%s\b' % name, s)) < 2: print("check_t23_oem_strings_1412: %s unused" % name); bad = 1
for addr, size, name in re.findall(r'\{ 0x(e[0-9a-f]{6})u, (\d+)u, .*?\b(oemd?_str_[0-9a-f]+)\b', s):
    if name not in defs: print("check_t23_oem_strings_1412: %s not defined" % name); bad = 1; continue
    if int(addr, 16) - 0xe000000 != int(name.split('_')[-1], 16): print("check_t23_oem_strings_1412: %s at 0x%s" % (name, addr)); bad = 1
    if int(size) != clen(defs[name]) + 1: print("check_t23_oem_strings_1412: %s size %s" % (name, size)); bad = 1
pf = re.compile(r'^\tr_v0 = \(uint32_t\)\(.*(&isp_printf \+ 0|LIFT_XLATE\(r_v0 \+ \(uint32_t\)0\))')
for i, l in enumerate(L):
    if pf.match(l) and L[i + 1].startswith('\tr_a0 = (uint32_t)(0u + (uint32_t)') and L[i + 2] == '\tr_v0 = 0;':
        print("check_t23_oem_strings_1412: %s:%d isp_printf call removed" % (sys.argv[1], i + 3)); bad = 1
if not defs: print("check_t23_oem_strings_1412: no strings in %s" % sys.argv[1]); bad = 1
sys.exit(bad)
PY
done
[ $fail -eq 0 ] && echo "check_t23_oem_strings_1412: ok"
exit $fail
