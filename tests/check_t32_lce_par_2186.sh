#!/bin/sh
# openimp #2186: one set of LCE parameters per frame (t32_lce_t41), see t32_lce_par_2186.c.  --mutate: the live read, in the
# whole function or in its first block, is found.
cd "$(dirname "$0")" || exit 2
N=check_t32_lce_par_2186
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
run() {	# run <lce.h>: 0 pass, 1 fail, 3 no build
	mkdir -p "$T/i"; cp ../driver/t32/*.h "$T/i/"; [ "$1" = - ] || cp "$1" "$T/i/tx_isp_t32_lce.h"
	gcc -O1 -w -std=gnu99 -fno-strict-aliasing -I"$T/i" -Istubs -o "$T/h" t32_lce_par_2186.c || return 3
	timeout 60 "$T/h" > "$T/o" || return 1
}
run - || { cat "$T/o"; echo "$N: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	H=../driver/t32/tx_isp_t32_lce.h
	sed 's/^	u8 par\[T32_LCE_T41_PAR\];/	const u8 *par;/; s/^	memcpy(st\.par, par, sizeof(st\.par));/	st.par = par;/' $H > "$T/m1.h"
	sed 's/t32_lce_t41_blk1(st\.par, w, mode, ops);/t32_lce_t41_blk1(par, w, mode, ops);/' $H > "$T/m2.h"
	for k in 1 2; do
		cmp -s "$T/m$k.h" $H && { echo "$N: mutant $k does not apply"; exit 1; }
		run "$T/m$k.h"; [ $? -eq 1 ] || { echo "$N: mutant $k not found"; exit 1; }
	done
	echo "$N: 2 mutants killed"
fi
echo "$N: OK"
