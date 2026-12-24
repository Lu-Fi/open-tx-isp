#!/bin/sh
# check_t31_memopt_1154.sh [driver/t31]   (Lu-Fi/openimp#1154)
# The T31 module parameter isp_memopt defaults to 0 like the stock tx-isp-t31.ko, where isp_memopt
# lives in .bss (nm: 0000065c B isp_memopt; OEM module HLIL 0xa2cbc "isp_memopt = 0x0").
# The HLIL is not in the tree (openimp #1941): OTX_VENDOR_RE=<dir with tx-isp-t31.ko_hlil.txt> enables the reference check.
# 64 MB boards get isp_memopt=1 on the module line from the image build. A non-zero initialiser made
# every vendor comparison run different MDNS layouts (0x7814 0xf01100 vs 0xf11101) - see #1154.
d=${1:-$(dirname "$0")/../driver/t31}
f=$d/tx_isp_core.c
[ -f "$f" ] || { echo "usage: $0 [driver/t31]" >&2; exit 2; }
fail=0
code=$(grep -v '^[[:space:]]*\(/\*\|\*\|//\)' "$f")
n=$(echo "$code" | grep -cE '^int isp_memopt( = 0)?;')
[ "$n" -eq 1 ] || { echo "check_t31_memopt_1154: isp_memopt is not declared 'int isp_memopt;' (stock default 0, .bss)"; fail=1; }
echo "$code" | grep -qE '^int isp_memopt *= *[1-9]' && { echo "check_t31_memopt_1154: isp_memopt has a non-zero default (stock: 0)"; fail=1; }
echo "$code" | grep -qE '^module_param\(isp_memopt, int, S_IRUGO\);' || { echo "check_t31_memopt_1154: module_param(isp_memopt, int, S_IRUGO) missing"; fail=1; }
re=${OTX_VENDOR_RE:-$(dirname "$0")/../docs/re}/tx-isp-t31.ko_hlil.txt
if [ -f "$re" ]; then
	grep -qE '^000a2cbc +uint32_t isp_memopt = 0x0$' "$re" || { echo "check_t31_memopt_1154: vendor reference lost (hlil 0xa2cbc isp_memopt = 0x0)"; fail=1; }
fi
[ $fail -eq 0 ] && echo "check_t31_memopt_1154: OK"
exit $fail
