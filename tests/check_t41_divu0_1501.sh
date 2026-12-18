#!/bin/sh
# openimp #1501: vae_divu(x, 0) must give hi=x lo=0 like the XBurst2 divu (measured on T41 .34: 100/0 -> lo 0 hi 0x64)
set -e
D=$(dirname "$0")/..
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
run() {
	cat > "$T/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64;
#define unlikely(x) (x)
#define INT_MIN (-2147483647 - 1)
static int notes;
static void vae_fault_note(u32 a, u32 pc) { (void)a; (void)pc; notes++; }
C
	sed -n '/^static inline u64 vae_divu(/,/^}/p' "$1" >> "$T/t.c"
	cat >> "$T/t.c" <<'C'
int main(void)
{
	u64 r = vae_divu(100, 0, 0), z = vae_divu(0, 0, 0), n = vae_divu(7, 2, 0);
	if (r != ((u64)100 << 32) || z != 0 || n != (((u64)1 << 32) | 3) || notes != 2) { printf("bad %llx %llx %llx %d\n", (unsigned long long)r, (unsigned long long)z, (unsigned long long)n, notes); return 1; }
	return 0;
}
C
	cc -O1 -o "$T/t" "$T/t.c" && "$T/t"
}
H=$D/driver/t41/tx_isp_t41_vae.h
run "$H" || { echo "check_t41_divu0_1501: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	sed 's/return (u64)x << 32; }/return 0; }/' "$H" > "$T/m.h"
	cmp -s "$H" "$T/m.h" && { echo "check_t41_divu0_1501: mutant pattern stale"; exit 1; }
	run "$T/m.h" > /dev/null 2>&1 && { echo "check_t41_divu0_1501: mutant survived"; exit 1; }
fi
echo "check_t41_divu0_1501: ok"
