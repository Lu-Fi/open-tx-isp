#!/bin/sh
# check_t41_fix_div32_1860.sh [--mutate]   (openimp #1860, #1501)
# T41 t41ae_fix_div_32_at (stock fix_point_div_32 0x174e0): a zero divisor runs the long division on the XBurst2 divu
# result (lo = 0, hi = x: rem = num), e.g. pos 10, 25 << 10, 0 -> 0x3ff; before it returned 1 << (pos - 1).
# 1. host: the function text of driver/t41/tx_isp_t41_ae_c.inc compiled alone, fixed values; --mutate: the old
#    zero remainder must fail.
# 2. oracle (T41_OEM_KO + T41_RECOVERED_O, python3 unicorn/pyelftools; else SKIP): stock instructions with the
#    measured divu result against our object, tools/ko_emu/oracle_t41_fix_div32_1860.py; --mutate: 3 mutants must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_ae_c.inc
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
host() {
	cat > "$T/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint64_t u64;
#define likely(x) (x)
static int notes;
static void vae_fault_note(u32 a, u32 pc) { (void)a; (void)pc; notes++; }
static u64 vae_divu(u32 x, u32 y, u32 pc) { (void)pc; return ((u64)(x % y) << 32) | (x / y); }
C
	sed -n '/^static u32 t41ae_fix_div_32_at(/,/^}/p' "$1" >> "$T/t.c"
	grep -q 't41ae_fix_div_32_at' "$T/t.c" || { echo "check_t41_fix_div32_1860: t41ae_fix_div_32_at not found"; return 1; }
	cat >> "$T/t.c" <<'C'
int main(void)
{
	static const u32 v[][4] = {	/* pos, num, den, result */
		{ 10, 25 << 10, 0, 0x3ff }, { 10, 0, 0, 0x200 }, { 0, 5, 0, 0 }, { 1, 1, 0, 1 }, { 16, 0xffffffff, 0, 0xffff },
		{ 31, 0x80000000, 0, 0x40000000 }, { 10, 25 << 10, 25, 1 << 20 }, { 16, 1, 3, 0x5555 },
	};
	unsigned i, bad = 0;
	for (i = 0; i < sizeof(v) / sizeof(v[0]); i++) {
		u32 r = t41ae_fix_div_32_at(v[i][0], v[i][1], v[i][2], 0);
		if (r != v[i][3]) { printf("fix_div_32(%u, %#x, %#x) = %#x, want %#x\n", v[i][0], v[i][1], v[i][2], r, v[i][3]); bad++; }
	}
	if (notes != 6) { printf("zero-divisor notes %d, want 6\n", notes); bad++; }
	return bad != 0;
}
C
	cc -O1 -w -o "$T/t" "$T/t.c" && "$T/t"
}
host "$f" || { echo "check_t41_fix_div32_1860: FAIL (host)"; exit 1; }
if [ $mut = 1 ]; then
	sed 's/, (u64)num << 32);$/, 0);/' "$f" > "$T/m.inc"
	cmp -s "$f" "$T/m.inc" && { echo "check_t41_fix_div32_1860: source mutant did not apply"; exit 1; }
	host "$T/m.inc" >/dev/null 2>&1 && { echo "check_t41_fix_div32_1860: source mutant survived"; exit 1; }
fi
o=${T41_RECOVERED_O:-${T41_OBJ:-}}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "$o" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_fix_div32_1860: host ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_fix_div32_1860.py" "$T41_OEM_KO" "$o" --n "${N:-900}" 2>&1 | tail -1)
echo "$out" | grep -q ', 0 mismatches; stock instructions run 34 of 34$' || { echo "check_t41_fix_div32_1860: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3; do
		python3 "$K/oracle_t41_fix_div32_1860.py" "$T41_OEM_KO" "$o" --n 150 --mutate $k >/dev/null 2>&1 && { echo "check_t41_fix_div32_1860: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_fix_div32_1860: ok ($out)"
