#!/bin/sh
# openimp #1235: T41 private_get_isp_priv_mem reads the kernel exports ispmem_base / ispmem_size
# (stock tx-isp-t41.ko 4bf4e6fb 0x10f1c, SDK 1.2.5 tx-isp-funcs.c:866-871), not module statics nothing sets.
# usage: check_t41_ispmem_1235.sh [--mutate] <driver/t41 dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver/t41}; F=$D/tx_isp_t41_recovered.c
chk() {
  python3 -I - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
m = re.search(r'int32_t private_get_isp_priv_mem\(uint32_t \*base_out, uint32_t \*size_out\)\n\{(.*?)\n\}', s, re.S)
ok = bool(m) and 't41_kernel_u32("ispmem_base")' in m.group(1) and 't41_kernel_u32("ispmem_size")' in m.group(1)
ok = ok and not re.search(r'^static uint32_t ispmem_(base|size);', s, re.M) and '__symbol_get(sym)' in s
print("t41_ispmem_1235:", "ok" if ok else "FAIL")
sys.exit(0 if ok else 1)
PY
}
chk "$F" || exit 1
if [ $MUT = 1 ]; then
  T=$(mktemp); sed 's/\*base_out = t41_kernel_u32("ispmem_base");/*base_out = ispmem_base;/' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ispmem_1235: mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ispmem_1235: mutation caught"
fi
