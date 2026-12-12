#!/bin/sh
# Host test of openimp #1363: T41 tx_isp_video_link_destroy (cut out of tx_isp_t41_recovered.c) against a model of the
# vendor tx-isp-t41.ko 0x13b40 instructions: link = direct_mode ? 3 : a1 (movz), slot test blez, signed slt loop over
# configs[link] (pads 20 bytes apart), find_subdev_link_pad(src/dst), destroy both, ret 0 / -515 continue, else return ret.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T41_SRC:-$HERE/../driver/t41/tx_isp_t41_recovered.c}
W=$(mktemp -d); trap 'rm -rf $W' EXIT
python3 - "$SRC" "$W/fn.inc" <<'PY'
import re, sys
src = open(sys.argv[1], errors="replace").read().split("\n")
out = []
i = [k for k, l in enumerate(src) if l.startswith("struct t41_link_config {")]
assert len(i) == 1
j = i[0]
while src[j] != "};": j += 1
open(sys.argv[2] + ".h", "w").write("\n".join(src[i[0]:j + 1]) + "\n")
idx = [k for k, l in enumerate(src) if re.match(r"^int32_t tx_isp_video_link_destroy_isra_3\(", l) and not l.rstrip().endswith(";")]
assert len(idx) == 1
j = idx[0]
while src[j] != "}": j += 1
out += src[idx[0]:j + 1]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
struct tx_isp_subdev_pad_descriptor { uint8_t b[8]; };
struct t41_subdev_link_record { uint32_t w[5]; };
#include "fn.inc.h"
static int direct_mode;
static uint8_t padmem[6][16 * 20], subdev[4][64];
static struct t41_link_config configs[6];
static int findres[64], destres[64], nfind, ndest, nt;
static uintptr_t trace[256];
int64_t find_subdev_link_pad(void *isp, const struct tx_isp_subdev_pad_descriptor *d)
{ (void)isp; trace[nt++] = (uintptr_t)d; return findres[nfind++ & 63] ? (int64_t)(uintptr_t)subdev[nfind & 3] : 0; }
int32_t subdev_video_destroy_link(struct t41_subdev_link_record *l)
{ trace[nt++] = (uintptr_t)l; return destres[ndest++ & 63]; }
#include "fn.inc"
/* model of the vendor instructions (0x13b40..0x13c5c) */
static int32_t model(uintptr_t a0, uint32_t a1)
{
	uint32_t v0 = direct_mode ? a1 * 0 + 3 : a1;            /* li v0,3; movz v0,a1,v1 */
	int32_t *s1 = (int32_t *)(a0 + 292 + v0 * 4);
	if (*s1 <= 0) return 0;                                  /* blez */
	int32_t s6 = configs[v0].count; uintptr_t s2 = (uintptr_t)configs[v0].pads;
	for (int32_t s5 = 0; ; s5++, s2 += 20) {
		if (!(s5 < s6)) { *s1 = 0; return 0; }               /* slt; sw zero,292(s1) */
		uintptr_t s8 = (uintptr_t)find_subdev_link_pad((void *)a0, (void *)s2);
		uintptr_t a2 = (uintptr_t)find_subdev_link_pad((void *)a0, (void *)(s2 + 8));
		if (!s8 || !a2) continue;
		subdev_video_destroy_link((void *)(s8 + 8));
		int32_t r = subdev_video_destroy_link((void *)(a2 + 8));
		if (r && r != -515) return r;                         /* falls into the epilogue with v0 = r */
	}
}
int main(int argc, char **argv)
{
	static uint8_t g1[512], g2[512]; uintptr_t t1[256]; int n1, r1, r2, bad = 0, n, k;
	srand(1363);
	for (n = 0; n < 20000; n++) {
		uint32_t link = rand() % 5;
		direct_mode = rand() % 4 == 0;
		for (k = 0; k < 6; k++) { configs[k].pads = (void *)padmem[k]; configs[k].count = (rand() % 9) - 1; }
		for (k = 0; k < 64; k++) { int x = rand() % 8; findres[k] = rand() % 5 != 0; destres[k] = x == 0 ? -515 : x == 1 ? -22 : 0; }
		memset(g1, 0, sizeof g1);
		for (k = 0; k < 5; k++) ((int32_t *)(g1 + 292))[k] = (rand() % 3) - 1;
		memcpy(g2, g1, sizeof g1);
		nfind = ndest = nt = 0; r1 = model((uintptr_t)g1, link); n1 = nt; memcpy(t1, trace, sizeof t1);
		nfind = ndest = nt = 0; r2 = tx_isp_video_link_destroy_isra_3((uintptr_t)g2, link);
		if (r1 != r2 || memcmp(g1, g2, sizeof g1) || n1 != nt || memcmp(t1, trace, n1 * sizeof *t1)) {
			if (bad++ < 5) printf("MISMATCH case %d link %u dm %d ret %d/%d calls %d/%d\n", n, link, direct_mode, r1, r2, n1, nt);
		}
	}
	printf("t41_link_destroy_1363_host: %d cases, %d mismatches\n", n, bad);
	return bad != 0;
}
C
cc -std=gnu11 -O1 -w -I"$W" -o "$W/t" "$W/t.c"
"$W/t"
