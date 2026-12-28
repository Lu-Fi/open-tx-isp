#!/bin/sh
# t40_wdr_regs_539.sh [--mutate]: host guard for tisp_wdr_default_reg_refresh / tisp_wdr_direct_reg_refresh /
# tisp_wdr_softout_reg_refresh / tisp_wdr_param_array_get / _set in driver/t40/tx_isp_t40_recovered.c (openimp #539 / #1693) against frozen vendor results
# (t40_wdr_regs_539/expected.txt, tools/gen_t40_wdr_regs_539.py).  --mutate: source mutants must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
SRC="$H/../driver/t40/tx_isp_t40_recovered.c"
awk '/^\/\* Pack two 12-bit halfwords at p\+off/ {f=1} f {print} f && /^int32_t tisp_wdr_softout_reg_refresh\(uint32_t chan\)$/ {g=1} g && /^}/ {exit}' "$SRC" > "$T/t40_wdr_regs.c"
awk '/^\/\* \{ tool offset, used offset, bytes \}/ {f=1} f {print} f && /^int32_t tisp_wdr_param_array_set\(/ {g=1} g && /^}/ {exit}' "$SRC" > "$T/t40_wdr_get.c"
grep -q '^int32_t tisp_wdr_softout_reg_refresh(uint32_t chan)$' "$T/t40_wdr_regs.c" || { echo "t40_wdr_regs_539: functions not found"; exit 1; }
grep -q '^int32_t tisp_wdr_param_array_get(uint32_t chan, uint32_t dst, uintptr_t len_out)$' "$T/t40_wdr_get.c" || { echo "t40_wdr_regs_539: getter not found"; exit 1; }
grep -q '^int32_t tisp_wdr_param_array_set(uint32_t vinum, uint32_t src)$' "$T/t40_wdr_get.c" || { echo "t40_wdr_regs_539: setter not found"; exit 1; }
$CC -O1 -Wall -Wextra -Werror -I"$T" -o "$T/host" "$H/t40_wdr_regs_539/host.c"
"$T/host" "$H/t40_wdr_regs_539/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	mkdir -p "$T/m"
	sed "$expr" "$T/t40_wdr_regs.c" > "$T/m/t40_wdr_regs.c"; sed "$expr" "$T/t40_wdr_get.c" > "$T/m/t40_wdr_get.c"
	if cmp -s "$T/m/t40_wdr_regs.c" "$T/t40_wdr_regs.c" && cmp -s "$T/m/t40_wdr_get.c" "$T/t40_wdr_get.c"; then echo "t40_wdr_regs_539: mutant $name did not apply"; exit 1; fi
	$CC -O1 -w -I"$T/m" -o "$T/mut" "$H/t40_wdr_regs_539/host.c"
	if "$T/mut" "$H/t40_wdr_regs_539/expected.txt" > /dev/null; then echo "t40_wdr_regs_539: mutant $name survived"; exit 1; fi
	n=$((n + 1))
done <<'M'
def_seco|s/const uint8_t \*tool = (const uint8_t \*)(idx ? seco_wdr_tool_para : main_wdr_tool_para);/const uint8_t *tool = (const uint8_t *)main_wdr_tool_para;/
def_deghost|s/\*((uint8_t \*)&deghost_en + idx) = flag;/*((uint8_t *)\&deghost_en) = flag;/
def_780|s/(tool + 780) & 0xfff/(tool + 782) \& 0xfff/
dir_page|s/        blk = (idx + 12) << 11;/        blk = (idx + 48) << 11;/
dir_892|s/blk + 892, para->b22/blk + 3568, para->b22/
dir_1040|s/blk + 1040, para->b1300/blk + 4160, para->b1300/
so_div|s|) / -5 + 256) \* 16;|) / 5 + 256) * 16;|
so_clamp|s/    if (level >= 4096)/    if (level > 4096)/
so_blend|s/(256 - weight) \* u16\[12366 \/ 2\]) \/ 256);/(256 - weight) * u16[12366 \/ 2]) \/ 128);/
so_page|s/uint32_t page = (chan + 12) << 11;/uint32_t page = (chan + 12) << 10;/
so_deghost|s/    if (\*deghost == 1) {/    if (*deghost != 0) {/
so_curve_tail|s/system_reg_write(reg + 4 \* pairs, v\[2 \* pairs\] & mask);/system_reg_write(reg + 4 * pairs, v[2 * pairs - 1] \& mask);/
so_curve3|s/t40_wso_curve(page + 424, used + 9058, 40, 0xfff);/t40_wso_curve(page + 424, used + 9056, 40, 0xfff);/
so_words|s/u32\[820 \/ 4 + i\] & 0x1ffff/u32[820 \/ 4 + i] \& 0xffff/
so_956|s/t40_wso_pair(u16\[12372 \/ 2\], 0xffff, u16\[12370 \/ 2\], 0x1fff)/t40_wso_pair(u16[12372 \/ 2], 0xffff, u16[12370 \/ 2], 0xfff)/
so_last|s/system_reg_write(page + 1532, u16\[12444 \/ 2\] & 0x1fff);/system_reg_write(page + 1532, u16[12444 \/ 2] \& 0xfff);/
get_deghost|s/    if (tool\[1313\] == 1) {/    if (tool[1313] != 0) {/
get_curve|s/memcpy(tool + 782, used + 764, 54);/memcpy(tool + 782, used + 764, 52);/
get_row|s/{ 1258, 12556, 5 },/{ 1258, 12556, 6 },/
get_row2|s/{ 2644, 13956, 24 },/{ 2644, 13956, 23 },/
get_w56|s/(tool + 56) = \*(const uint32_t \*)(const void \*)(used + 12);/(tool + 56) = *(const uint32_t *)(const void *)(used + 16);/
get_len|s/\*(uint32_t \*)len_out = 2668;/*(uint32_t *)len_out = 2664;/
get_out|s/memcpy((void \*)(uintptr_t)dst, tool, 2668);/memcpy((void *)(uintptr_t)dst, tool, 2667);/
set_deg|s/^    \*((uint8_t \*)&deghost_en + chan) = tool\[1313\];$/    *((uint8_t *)\&deghost_en) = tool[1313];/
set_flag|s/^    if (tool\[1313\] == 1)$/    if (tool[1313] != 1)/
set_row|s/{ 1160, 1144, 16 },/{ 1160, 1144, 64 },/
set_40|s/^    \*(uint32_t \*)(void \*)(used + 40) = .*//
set_curves|s/memcpy(used + 13064, tool + 1680, 660);/memcpy(used + 13064, tool + 1680, 594);/
set_regs|s/^    tisp_wdr_direct_reg_refresh(chan);$//
so_mask9|s/t40_wso_curve(page + 1452, used + 12300, 16, 0x1ff);/t40_wso_curve(page + 1452, used + 12300, 16, 0xfff);/
M
echo "t40_wdr_regs_539: $n mutants killed"
