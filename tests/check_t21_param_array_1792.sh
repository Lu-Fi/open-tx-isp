#!/bin/sh
# check_t21_param_array_1792.sh [--mutate]   (openimp #1792, found by the #1784 cross-SoC check)
#
# T21 tisp_gib_param_array_set copied FROM the id as an address and, like tisp_defog_ / tisp_dpc_param_array_set,
# used sizes shifted by one id (24 bytes into the 8-byte tiziano_gib_r_g_linear, 132 into the 60-byte matrices, ...).
# Stock tx-isp-t21.ko 0x173b0 (gib), dpc / defog: memcpy(list, a1, vendor symbol size).
# Source guard: the stock sizes / source are present.  --mutate: a wrong size or source must fail the guard.
# Oracle part (vendor == ours over every id, tests/t21pa_*.spec) with T21_OEM_KO + T21_RECOVERED_O (object of this
# tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd); F21=$H/../driver/t21/tx_isp_t21_recovered.c
mut=0; [ "$1" = --mutate ] && mut=1
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() { grep -qF -- "$2" "$1" || { echo "check_t21_param_array_1792: missing: $2"; return 1; }; }
cases() {  # $1 file, $2 function: "id:size" per case (size = 'size = N' or the memcpy length)
	awk -v f="$2" '$0 ~ "^int32_t " f "\\(.*\\)$" {on=1} on && /^}/ {exit} on' "$1" |
		tr '\n' ' ' | sed 's/case /\ncase /g' | sed -n 's/^case \(0x[0-9a-f]*\):.*\(size = \|, \)\([0-9][0-9]*\)[;)].*/\1:\3/p' | tr '\n' ' '
}
run21() {
	need "$1" 'int32_t tisp_gib_param_array_set(int32_t param_id, int32_t src)' &&
	need "$1" '	memcpy(dst, (void *)src, size);' &&
	[ "$(cases "$1" tisp_gib_param_array_set)" = "0x30:24 0x31:8 0x32:8 0x33:36 0x34:36 0x35:36 0x36:36 0x37:36 0x38:16 0x39:60 0x3a:132 0x3b:132 0x3c:132 0x3d:132 0x3e:132 0x3f:132 0x40:132 0x41:132 0x42:132 0x43:60 0x44:60 0x45:60" ] &&
	[ "$(cases "$1" tisp_defog_param_array_set | cut -d' ' -f7-22)" = "0x15a:56 0x15b:44 0x15c:44 0x15d:56 0x15e:96 0x15f:124 0x160:40 0x161:40 0x162:40 0x163:24 0x164:36 0x165:36 0x166:36 0x167:36 0x168:36 0x169:36" ] &&
	[ "$(cases "$1" tisp_dpc_param_array_set | tr ' ' '\n' | grep -E '^0x(9f|a4):' | tr '\n' ' ')" = "0x9f:56 0xa4:24 " ] ||
	{ echo "check_t21_param_array_1792: setter sizes differ from stock"; return 1; }
}
run21 "$F21" || exit 1
echo "check_t21_param_array_1792: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {
		n=$((n + 1))
		sed "$2" "$F21" > "$W/m.c"; run21 "$W/m.c" > /dev/null && { echo "check_t21_param_array_1792: mutant '$1' survived"; m=1; }
	}
	mutant gibsrc 's|memcpy(dst, (void \*)src, size);|memcpy(dst, (void *)param_id, size);|'
	mutant gibsz '/dst = &tiziano_gib_r_g_linear;/{n;s/size = 8;/size = 24;/}'
	mutant defogsz 's|memcpy(&param_defog_dark_ct_array, (void \*)src, 56);|memcpy(\&param_defog_dark_ct_array, (void *)src, 44);|'
	mutant dpcsz 's|memcpy(&dpc_d_m2_con_par_array, (void \*)src, 24);|memcpy(\&dpc_d_m2_con_par_array, (void *)src, 64);|'
	[ $m = 0 ] || exit 1
	echo "check_t21_param_array_1792: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_t21_param_array_1792: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
if [ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ]; then
	for s in gib dpc defog; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T21_OEM_KO" "$T21_RECOVERED_O" "$H/t21pa_$s.spec" --n "${N:-400}" 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t21_param_array_1792: oracle $s FAIL: $out"; exit 1; }
	done
	echo "check_t21_param_array_1792: T21 oracle ok (vendor == ours, every id)"
else echo "check_t21_param_array_1792: T21 oracle SKIP (T21_OEM_KO / T21_RECOVERED_O missing)"; fi
