#!/bin/sh
# t41_wdr_en_host.sh [--mutate]: openimp #1137 host check of the readable T41 tisp_s_wdr_en against the stock
# tx-isp-t41.ko (md5 4bf4e6fb) traces in t41_wdr_en_host.c; --mutate: five one-token changes must fail.
H=$(cd "$(dirname "$0")" && pwd); SRC=$H/../driver/t41/tx_isp_t41_recovered.c
CC=${HOSTCC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
extract() { # $1 source $2 header: from the T41_WDR_LA guard to the end of tisp_s_wdr_en
	python3 - "$1" "$2" <<'PY'
import sys
s = open(sys.argv[1]).read(); i = s.index('#ifndef T41_WDR_LA\n')
j = s.index('int32_t tisp_s_wdr_en(uint32_t ch, uint32_t en, uint32_t mode)\n{', i); k = s.index('\n}\n', j) + 3
open(sys.argv[2], 'w').write(s[i:k])
PY
}
run() { extract "$1" "$W/t41_wdr_en_body.h" && $CC -O1 -no-pie -fno-pic -w -I"$W" -o "$W/t" "$H/t41_wdr_en_host.c" && "$W/t"; }
run "$SRC" || exit 1
# ispcore_s_wdr_en (stock 0x73ed4): tail call tisp_s_wdr_en(arg[1], arg[0], isp_mbus_to_bayer(...)) (0x73f20..0x73f44)
python3 - "$SRC" <<'PY' || { echo "t41_wdr_en_host: ispcore_s_wdr_en does not tail-call tisp_s_wdr_en like stock"; exit 1; }
import sys, re
s = open(sys.argv[1]).read(); i = s.index('int32_t ispcore_s_wdr_en(uintptr_t sd_addr, uintptr_t arg_addr)\n{'); b = s[i:s.index('\n}\n', i)]
# readable form (bit-exact with the lift, #539): arg = { enable (+0), vinum (+4) }
ok = '        uint32_t enable;\n        uint32_t vinum;\n    } *arg = (void *)arg_addr;' in b and 'vinum = arg->vinum;' in b \
    and 'enable = arg->enable;' in b and 'return tisp_s_wdr_en(vinum, enable, (uint32_t)bayer);' in b
sys.exit(0 if ok else 1)
PY
[ "$1" = "--mutate" ] || exit 0
n=0
for m in 'en, 1, (int32_t)dnw_b\[1\]|en, 1, (int32_t)dnw_b[3]' 'top \&= ~8U;|top \&= ~4U;' '(int32_t)mode >> 8) \& 0x300)|(int32_t)mode >> 9) \& 0x300)' \
	'if (i == 100000) {|if (i == 1000) {' 'for (i = 0; !(system_reg_read(0x204) \& 1); i++) {|for (i = 0; !(system_reg_read(0x204) \& 1);) {'; do
	n=$((n + 1)); sed "s|$m|" "$SRC" > "$W/m.c" || { echo "t41_wdr_en_host: mutation $n sed error"; exit 1; }; cmp -s "$SRC" "$W/m.c" && { echo "t41_wdr_en_host: mutation $n did not apply"; exit 1; }
	run "$W/m.c" > /dev/null && { echo "t41_wdr_en_host: mutation $n not detected"; exit 1; }
done
echo "t41_wdr_en_host: --mutate ok ($n mutations detected)"
