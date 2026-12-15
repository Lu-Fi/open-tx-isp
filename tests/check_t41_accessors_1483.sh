#!/bin/sh
# check_t41_accessors_1483.sh: T41 le16/le32/put32 accessors are word accesses (openimp #1483) and give the byte-wise values at every alignment.
# Extracts the accessor block of tx_isp_t41_tmo.h, runs it against a byte-wise reference, then mutates it (must fail).
d=${1:-$(dirname "$0")/../driver/t41}; f=$d/tx_isp_t41_tmo.h
[ -f "$f" ] || { echo "usage: $0 [driver/t41]" >&2; exit 2; }
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
awk '/Little-endian targets: one/{p=1;next} p&&/^#endif/{print; exit} p' "$f" > "$W/blk.h"
grep -q t41_le_u32 "$W/blk.h" && grep -q t41_tmo_le16 "$W/blk.h" || { echo "check_t41_accessors_1483: block not found"; exit 1; }
cat > "$W/t.c" <<'C'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "blk.h"
static void put_ref(unsigned char *p, unsigned v) { p[0]=v; p[1]=v>>8; p[2]=v>>16; p[3]=v>>24; }
int main(void)
{
	unsigned char b[512], c[512], r[512]; unsigned i, k, bad = 0; srand(1483);
	for (i = 0; i < sizeof b; ++i) b[i] = rand();
	for (k = 0; k < 64; ++k) for (i = 0; i + 4 < 256; ++i) {
		unsigned l16 = b[i] | (b[i+1] << 8), l32 = l16 | ((unsigned)(b[i+2] | (b[i+3] << 8)) << 16);
		if (t41_tmo_le16(b + i) != l16 || t41_tmo_le32(b + i) != l32) bad++;
		memcpy(c, b, sizeof c); memcpy(r, b, sizeof r);
		((struct t41_le_u32 *)(c + i))->v = l32 ^ k * 0x01010101U; put_ref(r + i, l32 ^ k * 0x01010101U);
		if (memcmp(c, r, sizeof c)) bad++;
	}
	printf("accessor diffs %u\n", bad); return bad != 0;
}
C
run() { $CC -std=gnu11 -O2 -Wall -I"$W" -o "$W/t" "$W/t.c" && "$W/t" >/dev/null; }
run || { echo "check_t41_accessors_1483: FAIL real block"; exit 1; }
sed '/^#else/,$d' "$W/blk.h" | grep -q '__builtin_memcpy\|p\[1\] << 8' && { echo "check_t41_accessors_1483: FAIL block not a word access"; exit 1; }
for h in tx_isp_t41_adr.h tx_isp_t41_ae.h; do grep -q 't41_le_u32 \*)p)->v = v' "$d/$h" || { echo "check_t41_accessors_1483: FAIL $h put32 is not a word store"; exit 1; }; done
mut() { cp "$W/blk.h" "$W/orig.h"; sed "$2" "$W/orig.h" > "$W/blk.h"; cmp -s "$W/orig.h" "$W/blk.h" && { echo "mutation $1 did not apply"; return 1; }
	if run 2>/dev/null; then echo "check_t41_accessors_1483: mutation $1 NOT detected"; cp "$W/orig.h" "$W/blk.h"; return 1; fi
	echo "check_t41_accessors_1483: mutation $1 detected"; cp "$W/orig.h" "$W/blk.h"; }
fail=0
mut le16-width 's/unsigned short v;/unsigned char v;/' || fail=1
mut le32-high 's/return ((const struct t41_le_u32 \*)p)->v;/return ((const struct t41_le_u32 *)p)->v >> 1;/' || fail=1
mut le16-off 's/return ((const struct t41_le_u16 \*)p)->v;/return ((const struct t41_le_u16 *)(p + 1))->v;/' || fail=1
[ $fail = 0 ] && echo "check_t41_accessors_1483: ok (3/3 mutations detected)"; exit $fail
