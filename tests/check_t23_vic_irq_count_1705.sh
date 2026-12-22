#!/bin/sh
# check_t23_vic_irq_count_1705.sh [driver/t23]   (openimp #1705)
# isp-w02 (stock isp_vic_frd_show, tx-isp-t23.ko 0x1074) prints the VIC frame count (vic+0x164)
# and the 13 VIC error words.  The stock writer is isp_vic_interrupt_service_routine (0x3124,
# lifted bit-exact).  The live VIC path (isp_irq_handle_body) must feed the same counters:
#  1. isp_irq_handle_body calls t23_vic_irq_count(sd, pending0, pending1) in the VIC branch;
#  2. host run: for every status0/status1 bit, with vic_start_ok 0, 1 and 2 (2 = counted, no restart), the helper leaves
#     frame_count and vic_err_words[] exactly as the lifted stock ISR does, and (#1710) calls
#     vic_framedone_irq_function exactly when the stock ISR does.
d=${1:-$(dirname "$0")/../driver/t23}
f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
CC=${HOSTCC:-cc}
fail=0
vic=$(sed -n '/^static int32_t isp_irq_handle_body(int32_t irq, void \*dev_id)$/,/^    if (sd == regtrace_t23_core_sd) {/p' "$f")
echo "$vic" | grep -q 't23_vic_irq_count(sd, pending0, pending1);' ||
	{ echo "check_t23_vic_irq_count_1705: live VIC path does not feed frame_count/vic_err_words"; fail=1; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
{
	cat <<'H'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
typedef uint32_t u32;
static int vic_start_ok;
static uint32_t vic_err_words[13];
#define hweight32(x) ((u32)__builtin_popcount(x))
#define isp_printf(...) ((void)0)
static int fd_calls, mdma_calls;
H
	sed -n '/^#define vic_err (vic_err_words\[0\])$/,/^#define data_a8f70 (vic_err_words\[12\])$/p' "$f"
	sed -n '/^struct t23_vic_irq_regs {$/,/^#define T23_VIC_IRQ_RESTART_MASK/p' "$f"
	echo 'struct tx_isp_vic_device;'
	echo 'static void vic_framedone_irq_function(void *v) { (void)v; fd_calls++; }'
	echo 'static void vic_mdma_irq_function(struct tx_isp_vic_device *v, int c) { (void)v; (void)c; mdma_calls++; }'
	sed -n '/^int64_t isp_vic_interrupt_service_routine(uintptr_t ctx, uint32_t value)$/,/^}$/p' "$f"
	sed -n '/^static void t23_vic_irq_count(unsigned char \*sd, u32 pending, u32 pending2)$/,/^}$/p' "$f"
	cat <<'M'
int main(void)
{
	unsigned char *mem = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE,
				  MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	struct t23_vic_irq_subdev *sd = (void *)mem;
	struct t23_vic_irq_regs *regs = (void *)(mem + 0x1000);
	struct t23_vic_irq_device *dev = (void *)(mem + 0x2000);
	uint32_t ref_w[13], ref_fc;
	int ref_fd;
	int bad = 0, n = 0, ok, w, b;

	if (mem == MAP_FAILED)
		return 2;
	sd->regs = regs;
	sd->vic = dev;
	dev->regs = regs;
	for (ok = 0; ok < 3; ok++)
		for (w = 0; w < 2; w++)
			for (b = 0; b < 32; b++) {
				u32 st[2] = { 0, 0 };

				st[w] = 1U << b;
				if (ok == 1 && w == 0 && (st[0] & T23_VIC_IRQ_RESTART_MASK))
					continue; /* stock restart loop needs a live VIC; ok=2 counts them */
				vic_start_ok = ok;
				memset(vic_err_words, 0, sizeof(vic_err_words));
				dev->frame_count = 0;
				memset(regs, 0, sizeof(*regs));
				regs->status[0] = st[0];
				regs->status[1] = st[1];
				fd_calls = 0;
				isp_vic_interrupt_service_routine((uintptr_t)sd, 0);
				memcpy(ref_w, vic_err_words, sizeof(ref_w));
				ref_fc = dev->frame_count;
				ref_fd = fd_calls;
				fd_calls = 0;
				memset(vic_err_words, 0, sizeof(vic_err_words));
				dev->frame_count = 0;
				t23_vic_irq_count((unsigned char *)sd, st[0], st[1]);
				n++;
				if (ref_fc != dev->frame_count || ref_fd != fd_calls ||
				    memcmp(ref_w, vic_err_words, sizeof(ref_w))) {
					printf("DIFF ok=%d status%d bit %d: stock fc=%u fd=%d, helper fc=%u fd=%d\n",
					       ok, w, b, ref_fc, ref_fd, dev->frame_count, fd_calls);
					bad++;
				}
			}
	printf("cases=%d diff=%d\n", n, bad);
	return bad ? 1 : 0;
}
M
} > "$t/t.c"
if ! $CC -O0 -w -o "$t/t" "$t/t.c" 2>"$t/err"; then
	head -5 "$t/err"
	echo "check_t23_vic_irq_count_1705: host build failed"
	exit 1
fi
out=$("$t/t") || { echo "$out" | head -10; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_vic_irq_count_1705: OK ($(echo "$out" | tail -1))"
[ $fail -eq 0 ] || echo "check_t23_vic_irq_count_1705: FAIL"
exit $fail
