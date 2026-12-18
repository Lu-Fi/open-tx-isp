#!/bin/sh
# Host test of openimp #1366: T40 fs_slake_module (cut out of tx_isp_t40_recovered.c) against a model of the vendor
# tx-isp-t40.ko 0x104f4 instructions: -22 for NULL / error pointer, 0 when already slaked (+284 == 1), else a signed
# loop over +280 channels of 900 bytes at *(+276): state 4 -> vb2 streamoff + queue free, misc deregister when
# +40 is set (then 0), state 1; finally +284 = 1.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T40_SRC:-$HERE/../driver/t40/tx_isp_t40_recovered.c}
W=$(mktemp -d); trap 'rm -rf $W' EXIT
python3 - "$SRC" "$W/fn.inc" <<'PY'
import re, sys
src = open(sys.argv[1], errors="replace").read().split("\n")
idx = [k for k, l in enumerate(src) if re.match(r"^int32_t fs_slake_module\(uintptr_t fs_addr\)$", l)]
assert len(idx) == 1
j = idx[0]
while src[j] != "}": j += 1
open(sys.argv[2], "w").write("\n".join(src[idx[0]:j + 1]) + "\n")
PY
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define EINVAL 22
static uintptr_t trace[512]; static int nt;
int32_t __frame_channel_vb2_streamoff(uintptr_t a0, uint32_t a1) { trace[nt++] = 1; trace[nt++] = a0; trace[nt++] = a1; return 0; }
int32_t __vb2_queue_free(void *q, int32_t n) { trace[nt++] = 2; trace[nt++] = (uintptr_t)q; trace[nt++] = (uint32_t)n; return 0; }
int32_t private_misc_deregister(void *m) { trace[nt++] = 3; trace[nt++] = (uintptr_t)m; return 0; }
#include "fn.inc"
static int32_t model(uintptr_t a0)
{
	if (a0 == 0 || !(a0 < (uintptr_t)-4095)) return -22;
	uint8_t *s1 = (uint8_t *)a0;
	if (*(uint32_t *)(s1 + 284) == 1) return 0;
	for (int32_t s2 = 0; s2 < *(int32_t *)(s1 + 280); s2++) {
		uint8_t *s0 = (uint8_t *)(uintptr_t)(s2 * 900 + *(uint32_t *)(s1 + 276));
		if (*(uint32_t *)(s0 + 740) == 4) {
			__frame_channel_vb2_streamoff((uintptr_t)s0, *(uint32_t *)(s0 + 44));
			__vb2_queue_free(s0 + 44, *(int32_t *)(s0 + 536));
		}
		if (*(uint32_t *)(s0 + 40)) { private_misc_deregister(s0); *(uint32_t *)(s0 + 40) = 0; }
		*(uint32_t *)(s0 + 740) = 1;
	}
	*(uint32_t *)(s1 + 284) = 1;
	return 0;
}
int main(void)
{
	static uint8_t f1[300], f2[300], c1[6 * 900], c2[6 * 900]; uintptr_t t1[512]; int n1, bad = 0, n, k;
	if (fs_slake_module(0) != -22 || model(0) != -22) bad++;
	if (fs_slake_module((uintptr_t)-5) != -22) bad++;
	srand(1366);
	for (n = 0; n < 20000; n++) {
		memset(f1, 0, sizeof f1); memset(c1, 0, sizeof c1);
		*(uint32_t *)(f1 + 284) = rand() % 4 == 0;
		*(int32_t *)(f1 + 280) = (rand() % 8) - 1;
		for (k = 0; k < 6; k++) {
			*(uint32_t *)(c1 + k * 900 + 740) = rand() % 6; *(uint32_t *)(c1 + k * 900 + 40) = rand() % 2;
			*(uint32_t *)(c1 + k * 900 + 44) = rand(); *(uint32_t *)(c1 + k * 900 + 536) = rand() % 9;
		}
		memcpy(f2, f1, sizeof f1); memcpy(c2, c1, sizeof c1);
		*(uint32_t *)(f1 + 276) = (uint32_t)(uintptr_t)c1; *(uint32_t *)(f2 + 276) = (uint32_t)(uintptr_t)c2;
		if ((uintptr_t)c1 >> 32) { printf("t40_fs_slake_1366_host: SKIP (64-bit heap address)\n"); return 0; }
		nt = 0; int r1 = model((uintptr_t)f1); n1 = nt; memcpy(t1, trace, sizeof t1);
		nt = 0; int r2 = fs_slake_module((uintptr_t)f2);
		for (k = 0; k < n1; k++) if (t1[k] >= (uintptr_t)c1 && t1[k] < (uintptr_t)c1 + sizeof c1) t1[k] += (uintptr_t)c2 - (uintptr_t)c1;
		if (r1 != r2 || n1 != nt || memcmp(t1, trace, n1 * sizeof *t1) || memcmp(c1, c2, sizeof c1)
		    || memcmp(f1, f2, 276) || memcmp(f1 + 280, f2 + 280, 20)) { if (bad++ < 5) printf("MISMATCH case %d ret %d/%d calls %d/%d\n", n, r1, r2, n1, nt); }
	}
	printf("t40_fs_slake_1366_host: %d cases, %d mismatches\n", n, bad);
	return bad != 0;
}
C
cc -std=gnu11 -O1 -w -no-pie -I"$W" -o "$W/t" "$W/t.c"   # -no-pie: static buffers below 4 GiB (32-bit pointer words)
"$W/t"
