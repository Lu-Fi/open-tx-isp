#!/bin/sh
# check_t21_dpc_mask_2695.sh [--mutate] [driver/t21]   (openimp #2695)
# tisp_dpc_s_par_cfg clears bits 27..31 of 0x204 and sets bit 27 from the bank (stock tx-isp-t21.ko 0x22fd0: mask 0x07ffffff).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
f=${1:-$(cd "$(dirname "$0")" && pwd)/../driver/t21}/tx_isp_t21_recovered.c; nm=check_t21_dpc_mask_2695
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t21]" >&2; exit 2; }
run() {
	perl -0ne 'exit(/\ntisp_dpc_s_par_cfg\(|\w tisp_dpc_s_par_cfg\(/ && /system_reg_read\(0x204\) & 0x0?7ffffff\) \| \(p\[0\] << (0x1b|27)\)/ ? 0 : 1)' "$1"
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
	perl -0pe 's/0x204\) & 0x07ffffff/0x204) & 0x7fffffff/' "$f" >"$W/m.c"
	cmp -s "$f" "$W/m.c" && { echo "$nm: mutant did not apply"; exit 1; }
	run "$W/m.c" && { echo "$nm: mutant survived"; exit 1; }
	echo "$nm --mutate: 1/1 mutants fail"; exit 0
fi
run "$f" || { echo "$nm: 0x204 keeps the old static correction bit"; exit 1; }
echo "$nm: ok"
