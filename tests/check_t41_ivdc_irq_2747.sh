#!/bin/sh
# check_t41_ivdc_irq_2747.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #2747)
# The real T41 isp_irq_handle with the real IVDC interrupt handler behind it, on the host: every status word with a
# source is acknowledged and answered with IRQ_HANDLED (stock 1.2.5 tx-isp-t41.ko 0xed8c: always 1), status 0 with
# IRQ_NONE.  With IRQ_NONE for real sources the kernel switches IRQ 21 off after 99900 of 100000.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t41}/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d) || exit 2
trap 'rm -rf "$W"' EXIT
cat > "$W/main.c" <<'C'
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#define IRQ_NONE 0
#define IRQ_HANDLED 1
#define IRQ_WAKE_THREAD 2
#define LIFT_LIKELY(x) (x)
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
#define t41_note(...) ((void)0)
struct clk; struct completion { int n; };
typedef struct { int l; } spinlock_t;
static const char LC63[] = "", t41_1139_211[] = "";
static int printed;
static int isp_printf(int l, const char *s) { (void)l; (void)s; return printed; }
static int done;
static void private_complete(struct completion *c) { (void)c; done++; }
static void t41_ivdc_irq_notify_state(uintptr_t sd) { (void)sd; }
static bool t41_kernel_data_ptr(const void *p) { return p != NULL; }
static uint32_t ivdc_stream_state, ivdc_fifo_c_overflow, ivdc_fifo_y_overflow, ivdc_ddr_c_overflow, ivdc_ddr_y_overflow;
static uint32_t isp_frm_done, isp_frm_start, vpu0_end, vpu0_half_end, vpu1_end, vpu1_half_end, vpu_err, isp_rst;
static uint32_t isp_frm_err, vpu_stop_over, vpu_discard_over, ivdc_dma_done;
#include "src.inc"
static uint32_t privmem[256], regmem[64];
static struct t41_ivdc_irq_sd sd;
static int32_t call_ivdc(void *s, int32_t irq, void *d) { (void)s; (void)irq; (void)d; return ivdc_core_interrupt_service_routine((uintptr_t)&sd); }
static int bad;
static void one(struct t41_irq_subdev *o, struct t41_ivdc_irq_regs *r, uint32_t st, int want)
{
	int got;

	r->irq_status = st;
	r->irq_clear = 0;
	got = isp_irq_handle(21, o->irq_info);
	if (got != want || r->irq_clear != st) {
		printf("FAIL: status %#x: answer %d, expected %d, acknowledged %#x\n", st, got, want, r->irq_clear);
		bad = 1;
	}
}
int main(void)
{
	static struct t41_irq_subdev owner, child;
	static struct t41_irq_core_ops core = { .interrupt = call_ivdc };
	static struct t41_irq_ops ops = { &core };
	struct t41_ivdc_irq_regs *r = (void *)regmem;
	int i;

	sd.priv = (void *)privmem;
	sd.priv->regs = r;
	for (i = 0; i < 2; i++) {		/* as the owner of the line and as a child */
		owner.ops = i ? NULL : &ops;
		child.ops = &ops;
		owner.children[3] = i ? &child : NULL;
		one(&owner, r, 0, IRQ_NONE);
		for (int b = 0; b < 32; b++)
			for (printed = 0; printed < 3; printed++)
				one(&owner, r, 1U << b, IRQ_HANDLED);
		one(&owner, r, ~0U, IRQ_HANDLED);
	}
	return bad;
}
C
run() {
	awk '/^struct t41_(irq_core_ops|irq_ops|irq_subdev|ivdc_irq_regs|ivdc_irq_priv|ivdc_irqdev|ivdc_irq_sd) \{/ {p = 1}
	     /^t41_irq_slot_core_ops\(struct/ {print "static struct t41_irq_core_ops *"; p = 1}
	     /^int32_t (ivdc_core_interrupt_service_routine|isp_irq_handle)\(.*[^;]$/ {p = 1}
	     /^#define T41_IRQ_SLOTS / || p {print} /^}/ {p = 0}' "$1" > "$W/src.inc"
	${HOSTCC:-cc} -O1 -w -I"$W" -o "$W/t" "$W/main.c" 2> "$W/err" || { head -8 "$W/err"; return 3; }
	"$W/t"
}
run "$f" || { echo "check_t41_ivdc_irq_2747: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "check_t41_ivdc_irq_2747: ok"; exit 0; }
k=0
while IFS= read -r m; do
	sed "$m" "$f" > "$W/m.c"
	cmp -s "$f" "$W/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	run "$W/m.c" > "$W/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not noticed: $m"; head -3 "$W/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
s/^    return status ? IRQ_HANDLED : IRQ_NONE;/    return 0;/
s/^    return status ? IRQ_HANDLED : IRQ_NONE;/    return 1;/
s/^        isp_printf(1, (__extension__ ({ __asm__ volatile("" : : "r"(&LC63)); t41_1139_211; })));/        return isp_printf(1, t41_1139_211);/
EOF
echo "check_t41_ivdc_irq_2747: ok, $k mutations noticed"
