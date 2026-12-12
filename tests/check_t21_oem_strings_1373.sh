#!/bin/sh
# check_t21_oem_strings_1373.sh [driver/t21]   (openimp #1373)
#
# T21 OEM layer (tx_isp_t21_adr_oem.inc, lifted from the vendor tx-isp-t21.ko
# 61a560d5): the lifted isp_printf calls and the vendor-address table use the
# vendor .rodata.str1.4 strings (oem_str_<offset>), not empty one-byte
# placeholders (oem__LCnn printed an empty line for every OEM-layer log).
#  - no oem__LC placeholder left,
#  - every oem_str_<off> is defined once with a non-empty string and used,
#  - a table entry { 0xe000000 + off, size, oem_str_<off> } has size = length + 1.
# Exit 0 = ok, 1 = violation.
f=${1:-$(dirname "$0")/../driver/t21}/tx_isp_t21_adr_oem.inc
[ -f "$f" ] || { echo "usage: $0 [driver/t21]" >&2; exit 2; }
fail=0
no() { echo "check_t21_oem_strings_1373: $*"; fail=1; }
n=$(grep -c 'oem__LC[0-9]' "$f"); [ "$n" -eq 0 ] || no "$n oem__LC placeholder references left"
python3 - "$f" <<'PY' || fail=1
import re, sys
s = open(sys.argv[1]).read()
defs = dict(re.findall(r'^static const char (oem_str_[0-9a-f]+)\[\] __aligned\(4\) = "((?:[^"\\]|\\.)*)";$', s, re.M))
bad = 0
def clen(c): return len(bytes(c, 'latin1').decode('unicode_escape'))
for name, text in defs.items():
    if not text: print("check_t21_oem_strings_1373: %s empty" % name); bad = 1
    if len(re.findall(r'\b%s\b' % name, s)) < 2: print("check_t21_oem_strings_1373: %s unused" % name); bad = 1
for addr, size, name in re.findall(r'\{ 0x(e[0-9a-f]{6})u, (\d+)u, .*?\b(oem_str_[0-9a-f]+)\b', s):
    if name not in defs: print("check_t21_oem_strings_1373: %s not defined" % name); bad = 1; continue
    if int(addr, 16) - 0xe000000 != int(name[8:], 16): print("check_t21_oem_strings_1373: %s at 0x%s" % (name, addr)); bad = 1
    if int(size) != clen(defs[name]) + 1: print("check_t21_oem_strings_1373: %s size %s" % (name, size)); bad = 1
if len(defs) < 30: print("check_t21_oem_strings_1373: only %d strings" % len(defs)); bad = 1
sys.exit(bad)
PY
[ $fail -eq 0 ] && echo "check_t21_oem_strings_1373: ok"
exit $fail
