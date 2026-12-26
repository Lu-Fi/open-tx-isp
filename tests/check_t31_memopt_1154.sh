#!/bin/sh
# check_t31_memopt_1154.sh [driver/t31]   (Lu-Fi/openimp#1154)
# The T31 module parameter isp_memopt defaults to 0 like the stock tx-isp-t31.ko, where isp_memopt
# lives in .bss (nm: 0000065c B isp_memopt), i.e. starts at 0. With T31_OEM_KO (tools/oracle_env.sh) that is read from
# the stock module itself; without it only our side is checked and a SKIP line says so (openimp #1941).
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
if [ -n "${T31_OEM_KO:-}" ]; then
	"${MIPS_OBJDUMP:-mipsel-linux-objdump}" -t "$T31_OEM_KO" 2>/dev/null | grep -qE '[[:space:]]\.bss[[:space:]]+00000004[[:space:]]+isp_memopt$' ||
		{ echo "check_t31_memopt_1154: isp_memopt not found in .bss of the stock module $T31_OEM_KO (or objdump missing)"; fail=1; }
else
	echo "check_t31_memopt_1154: SKIP (T31_OEM_KO missing; stock side not checked)"
fi
[ $fail -eq 0 ] && echo "check_t31_memopt_1154: OK"
exit $fail
