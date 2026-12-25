#!/bin/sh
# t30_dis_mv_bound_2226_host.sh [--mutate]   (openimp #2226, beyond vendor)
# validate_motion_vectors walks cols * rows 24-byte records of the DIS motion buffer (t20_fsm_dis.motion_blocks,
# 0x1800 = 256 records).  The grid comes from reg 0x908 (5 bits each, up to 31 x 31 = 961), the vendor
# (tx-isp-t30.ko 0x375ac) has no bound: ~23 KB written past the buffer.  Ours returns -1 when cols * rows exceeds the
# buffer.  Host model on the real function text with a canary behind a 256-record buffer; --mutate: the vendor form
# (no bound) and off-by-one / byte-count bounds must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
d=$(cd "$(dirname "$0")" && pwd)
f=$d/../driver/t30/tx_isp_t30_recovered.c
hdr=$d/../driver/t20/tx_isp_t20_fsm.h
N=t30_dis_mv_bound_2226_host
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "$N: SKIP (no cc)"; exit 0; }
grep -q 'uint8_t motion_blocks\[0x1800\];' "$hdr" || { echo "$N: FAIL (t20_fsm_dis.motion_blocks is not 0x1800 bytes: update the model)"; exit 1; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
st=$(awk 'q{print; exit} /^struct tx_isp_t30_motion_block \{$/{p=1} p{print} p&&/^#define T30_DIS_MOTION_RECORDS/{q=1}' "$f")
fn=$(awk '/^int32_t validate_motion_vectors\(int32_t ctx, void \*blocks, int32_t cols, int32_t rows\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$st" ] && [ -n "$fn" ] || { echo "$N: FAIL (struct / define / function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
struct t20_fsm_dis { uint8_t motion_blocks[0x1800]; };
static int complexity_calls;
static int validate_complexity_test(void *b, int t) { (void)b; (void)t; complexity_calls++; return 1; }
M
		printf '%s\n%s\n' "$st" "$fn" | sed "$1"
		cat <<'M'
static struct { struct t20_fsm_dis dis; uint8_t canary[32 * 1024]; } m;
#define CK(c, s) do { if (!(c)) { printf("%s (line %d)\n", s, __LINE__); bad++; } } while (0)
static int canary_ok(void) { size_t i; for (i = 0; i < sizeof(m.canary); i++) if (m.canary[i] != 0xa5) return 0; return 1; }
static int grid(int c, int r)
{
	struct tx_isp_t30_motion_block *b = (void *)m.dis.motion_blocks; int i;
	memset(&m, 0, sizeof(m.dis)); memset(m.canary, 0xa5, sizeof(m.canary));
	for (i = 0; i < 256; i++) { b[i].base = 0; b[i].value = 20; b[i].valid = 7; }
	return validate_motion_vectors(1, m.dis.motion_blocks, c, r);
}
int main(void)
{
	struct tx_isp_t30_motion_block *b = (void *)m.dis.motion_blocks; int bad = 0, i, all;
	CK(T30_DIS_MOTION_RECORDS == 256, "record count is not 256");
	CK(validate_motion_vectors(0, m.dis.motion_blocks, 1, 1) == -1 && validate_motion_vectors(1, 0, 1, 1) == -1, "NULL args not -1");
	/* the largest legal grid: all 256 records validated, nothing behind the buffer */
	CK(grid(16, 16) == 0 && canary_ok(), "16 x 16 grid refused or overruns");
	for (all = 1, i = 0; i < 256; i++) all &= b[i].valid == 1; CK(all, "16 x 16 grid leaves records unvalidated");
	CK(grid(8, 32) == 0 && canary_ok(), "8 x 32 grid refused or overruns");
	/* grids past the buffer: refused, nothing written */
	CK(grid(16, 17) == -1 && canary_ok() && b[0].valid == 7, "16 x 17 grid not refused or writes");
	CK(grid(1, 257) == -1 && canary_ok() && b[0].valid == 7, "1 x 257 grid not refused or writes");
	CK(grid(31, 31) == -1 && canary_ok() && b[0].valid == 7, "31 x 31 grid not refused or writes (vendor overrun)");
	CK(grid(-2, -2) == -1 && canary_ok() && b[0].valid == 7, "negative grid not refused");
	CK(grid(0, 5) == 0 && grid(5, 0) == 0 && canary_ok(), "empty grid refused");
	return bad;
}
M
	} > $t/a.c
	$CC -w -O1 -o $t/a $t/a.c 2>$t/cc.err && timeout 10 $t/a
}
run 's/^$//' > $t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "$N: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/cols \* rows > T30_DIS_MOTION_RECORDS/0/' \
		's/cols \* rows > T30_DIS_MOTION_RECORDS/cols * rows >= T30_DIS_MOTION_RECORDS/' \
		's/cols \* rows > T30_DIS_MOTION_RECORDS/cols * rows > T30_DIS_MOTION_RECORDS + 1/' \
		's/ \/ sizeof(struct tx_isp_t30_motion_block)))/))/' \
		's/cols < 0 || rows < 0 || //' 's/^			block++;$/			;/'; do
		run "$m" > /dev/null 2>&1 && { echo "$N: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "$N: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "$N: PASS ($n/$n mutants fail)"; exit 0
fi
echo "$N: PASS"
