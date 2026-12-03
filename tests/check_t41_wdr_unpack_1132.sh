#!/bin/sh
# check_t41_wdr_unpack_1132.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1132)
# 1. Model check: stock tisp_wdr_get_data 0x3c4bc..0x3c4f8 (tx-isp-t41.ko 1.2.5, md5 4bf4e6fb) unpacks four 24-bit
#    sums from 12 packed bytes with lw, srl 24 + lwl 6, lhu + lwl 9, lwr 9 (mask 0xffffff).  A little-endian MIPS32
#    lwl/lwr model over 20000 random word-aligned buffers must give the byte formula b[3k] | b[3k+1]<<8 | b[3k+2]<<16.
# 2. Source guard: the readable tisp_wdr_get_data uses that byte formula (block sums + short histogram) and has no
#    lifted &ivdc_threshold_line + stock .bss offset left.  Full stock-vs-ours run: tools/ko_emu/oracle_t41_wdr_get_data.py.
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
run() {	# the readable tisp_wdr_get_data (#1132 rewrite): both 24-bit unpacks, no stock .bss offsets left
	body=$(awk '/^int32_t tisp_wdr_get_data\(uint32_t a0, uintptr_t a1\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t41_wdr_unpack_1132: tisp_wdr_get_data not found"; return 1; }
	echo "$body" | grep -qF 'sum[i] = b[3 * i] | b[3 * i + 1] << 8 | (uint32_t)b[3 * i + 2] << 16;' \
		|| { echo "check_t41_wdr_unpack_1132: block sums are not 24-bit bytes 3i..3i+2"; return 1; }
	echo "$body" | grep -qF 'hs[i] = b[1368 + 3 * i] | b[1368 + 3 * i + 1] << 8 | (uint32_t)b[1368 + 3 * i + 2] << 16;' \
		|| { echo "check_t41_wdr_unpack_1132: short histogram is not 24-bit bytes 1368+3i.."; return 1; }
	echo "$body" | grep -q 'ivdc_threshold_line\|asm: .*lw[lr]' && { echo "check_t41_wdr_unpack_1132: lifted .bss offsets / dropped lwl/lwr left"; return 1; }
	return 0
}
run "$f" || exit 1
echo "check_t41_wdr_unpack_1132: ok (lwl/lwr model = byte formula, readable C unpacks 24 bit, no lifted .bss offsets)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp); trap 'rm -f "$tmp"' EXIT
sed 's/hs\[i\] = b\[1368 + 3 \* i\] | b\[1368 + 3 \* i + 1\] << 8/hs[i] = b[1368 + 3 * i] | b[1368 + 3 * i] << 8/' "$f" > "$tmp"
cmp -s "$tmp" "$f" && { echo "check_t41_wdr_unpack_1132: mutation did not apply"; exit 1; }
run "$tmp" >/dev/null && { echo "check_t41_wdr_unpack_1132: mutation not caught"; exit 1; }
echo "check_t41_wdr_unpack_1132: --mutate ok"
# full stock-vs-ours run (Unicorn) when the stock ko (T41_OEM_KO, md5 4bf4e6fb) and a mipsel tx_isp_t41_recovered.o
# (T41_OBJ, the .o: the module link drops local symbols) are given
if [ -r "${T41_OEM_KO:-}" ] && [ -r "${T41_OBJ:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$(dirname "$0")/../tools/ko_emu/oracle_t41_wdr_get_data.py" "$T41_OEM_KO" "$T41_OBJ" --n 60 | tail -2 \
		|| { echo "check_t41_wdr_unpack_1132: FAIL (stock oracle)"; exit 1; }
else
	echo "check_t41_wdr_unpack_1132: stock oracle SKIP (T41_OEM_KO / T41_OBJ)"
fi
