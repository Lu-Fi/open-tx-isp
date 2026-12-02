#!/bin/sh
# check_t41_wdr_unpack_1132.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1132)
# 1. Model check: stock tisp_wdr_get_data 0x3c4bc..0x3c4f8 (tx-isp-t41.ko 1.2.5, md5 4bf4e6fb) unpacks four 24-bit
#    sums from 12 packed bytes with lw, srl 24 + lwl 6, lhu + lwl 9, lwr 9 (mask 0xffffff).  A little-endian MIPS32
#    lwl/lwr model over 20000 random word-aligned buffers must give the byte formula b[3k] | b[3k+1]<<8 | b[3k+2]<<16.
# 2. Source guard: the C block uses that byte formula for all four outputs and no dropped lwl/lwr is left in it.
# --mutate: a wrong byte index in the source must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
python3 - <<'PY' || exit 1
import random
def lwl(rt, mem, a):   # little-endian MIPS32: bytes a&~3 .. a into the high bytes of rt
    n = (a & 3) + 1; w = 0
    for i in range(n): w |= mem[(a & ~3) + i] << (8 * (4 - n + i))
    keep = (1 << (8 * (4 - n))) - 1
    return (rt & keep) | w
def lwr(rt, mem, a):   # bytes a .. a|3 into the low bytes of rt
    n = 4 - (a & 3); w = 0
    for i in range(n): w |= mem[a + i] << (8 * i)
    keep = 0xffffffff ^ ((1 << (8 * n)) - 1)
    return (rt & keep) | w
r = random.Random(1132)
for _ in range(20000):
    m = [r.randrange(256) for _ in range(16)]; t1 = 0xffffff
    a0 = m[0] | m[1] << 8 | m[2] << 16 | m[3] << 24
    o0 = a0 & t1; a0 >>= 24; a0 = lwl(a0, m, 6); o1 = a0 & t1
    a0 = m[6] | m[7] << 8; a0 = lwl(a0, m, 9); a0 &= t1; o2 = a0; a0 = lwr(a0, m, 9); o3 = a0
    want = [m[3*k] | m[3*k+1] << 8 | m[3*k+2] << 16 for k in range(4)]
    if [o0, o1, o2, o3] != want:
        print('check_t41_wdr_unpack_1132: lwl/lwr model differs', [o0, o1, o2, o3], want); raise SystemExit(1)
PY
run() {
	body=$(awk '/^tisp_wdr_get_data0x5bc:$/{p=1} p{print} p&&/goto tisp_wdr_get_data0x260;/{exit}' "$1")
	for k in 0 1 2 3; do
		b=$((k*3)); pat="(uint32_t)pk\[$b\] | (uint32_t)pk\[$((b+1))\] << 8 | (uint32_t)pk\[$((b+2))\] << 16"
		echo "$body" | grep -q "$pat" || { echo "check_t41_wdr_unpack_1132: output $k is not bytes $b..$((b+2))"; return 1; }
	done
	echo "$body" | grep -q 'asm: .*lw[lr]' && { echo "check_t41_wdr_unpack_1132: dropped lwl/lwr left in the block"; return 1; }
	return 0
}
run "$f" || exit 1
echo "check_t41_wdr_unpack_1132: ok (lwl/lwr model = byte formula, C block unpacks 4 x 24 bit)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp); trap 'rm -f "$tmp"' EXIT
sed 's/(uint32_t)pk\[9\] | (uint32_t)pk\[10\] << 8/(uint32_t)pk[8] | (uint32_t)pk[10] << 8/' "$f" > "$tmp"
cmp -s "$tmp" "$f" && { echo "check_t41_wdr_unpack_1132: mutation did not apply"; exit 1; }
run "$tmp" >/dev/null && { echo "check_t41_wdr_unpack_1132: mutation not caught"; exit 1; }
echo "check_t41_wdr_unpack_1132: --mutate ok"
