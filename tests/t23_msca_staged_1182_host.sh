#!/bin/sh
# t23_msca_staged_1182_host.sh [--mutate] [driver/t23/tx_isp_t23_core.c]   (Lu-Fi/openimp#1182)
# 0xd050 (MSCA mirror/flip + mode word) is staged: a write takes effect at the next frame latch and the register reads
# back the ACTIVE word until then (#1180, measured on a T23).  The driver keeps the last written word
# (t23_msca_d050_base/_write) and the msca_flip_skip_noop compare uses it.  Host proof: the staged helpers and
# regtrace_t23_isp_flip_apply are cut out of the driver and run against a latching register model:
#   1. flip on + restore within one frame -> after the latch the flip bits are off (the read-back compare skipped the restore);
#   2. an unchanged request after the latch is skipped (no 0xd010 request, the T41 restart-hang trigger);
#   3. no raw system_reg_read(0xd050) read-modify-write left outside t23_msca_d050_base.
# --mutate: the old read-back compare must fail case 1.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t23/tx_isp_t23_core.c}
[ -f "$f" ] || { echo "usage: $0 [--mutate] [tx_isp_t23_core.c]" >&2; exit 2; }
n=$(grep -c 'system_reg_read(0xd050' "$f")
[ "$n" = 1 ] || { echo "t23_msca_staged_1182_host: $n raw 0xd050 reads (only t23_msca_d050_base may read it)"; exit 1; }
t=$(mktemp -d /tmp/t23_msca_staged.XXXXXX) || exit 2
trap 'rm -rf "$t"' EXIT
awk '/^static uint32_t t23_msca_d050_staged / {on = 1} on {print} on && /^static void t23_msca_d050_write\(/ {w = 1} w && /^}/ {exit}' "$f" > "$t/staged.c"
awk '/^static uint32_t regtrace_t23_isp_flip_mode;/ {on = 1} on {print} on && /^static void regtrace_t23_isp_flip_apply\(/ {u = 1} u && /^}/ {exit}' "$f" > "$t/apply.c"
grep -q t23_msca_d050_write "$t/staged.c" && grep -q 'value == base' "$t/apply.c" || { echo "t23_msca_staged_1182_host: functions not found"; exit 1; }
run() {   # $1 = apply.c variant
cat > "$t/main.c" <<'EOT'
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
static uint32_t active = 0x7, pending = 0x7, requests;
static uint32_t system_reg_read(uint32_t r) { return r == 0xd050U ? active : 0; }
static void system_reg_write(uint32_t r, uint32_t v) { if (r == 0xd050U) pending = v; if (r == 0xd010U) requests++; }
static void latch(void) { active = pending; }
static bool regtrace_t23_msca_flip_skip_noop = true;
static unsigned char dpc_s_con_par_array[4];
static uint32_t regtrace_t23_get_le32(const void *p) { (void)p; return 0; }
static void regtrace_t23_msca_update_wait(void) {}
static void t23_osd_restart(void) {}
#define t23_crumb(a, b) ((void)0)
#define t23_crumb_set(a, b) ((void)0)
#include "staged.c"
#include "apply.c"
int main(void)
{
	int bad = 0;
	regtrace_t23_isp_flip_apply(3);      /* mirror + flip on */
	regtrace_t23_isp_flip_apply(0);      /* restored in the same frame */
	latch();
	if (active & 0x3f3f0000U) { printf("case 1: flip bits 0x%08x after set+restore in one frame\n", active); bad = 1; }
	requests = 0;
	regtrace_t23_isp_flip_apply(0);      /* unchanged after the latch */
	if (requests) { printf("case 2: update request for an unchanged word\n"); bad = 1; }
	regtrace_t23_isp_flip_apply(1); latch();
	if ((active & 0x3f3f0000U) != (7U << 16 | 7U << 24)) { printf("case 3: mirror 0x%08x\n", active); bad = 1; }
	return bad;
}
EOT
cc -O1 -Wall -Wno-unused-function -o "$t/m" "$t/main.c" && "$t/m"
}
run || { echo "t23_msca_staged_1182_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	sed -i 's/uint32_t base = t23_msca_d050_base();/uint32_t base = system_reg_read(0xd050U);/' "$t/apply.c"
	run >/dev/null && { echo "t23_msca_staged_1182_host: mutant (read-back compare) survived"; exit 1; }
	echo "t23_msca_staged_1182_host: mutant killed"
fi
echo "t23_msca_staged_1182_host: ok"
