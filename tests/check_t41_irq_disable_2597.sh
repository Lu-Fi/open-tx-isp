#!/bin/sh
# check_t41_irq_disable_2597.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #2597, beyond vendor)
# Stock (tx-isp-t41.ko 0x338c, 0x72a24, 0xf1dc) calls disable_irq() with a spinlock held and irqs off; disable_irq()
# may sleep in synchronize_irq().  The four disable paths of the driver run on the host against a kernel model that
# counts held locks: masking under the lock, the wait and the clock calls (clk_prepare mutex) outside, one wait each.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t41}/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
CC=${HOSTCC:-gcc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
cat > "$W/main.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>
#include <stdbool.h>
typedef uint32_t u32;
#define KERN_WARNING ""
#define t41_trace_printk(...) do { } while (0)
#define t41_note(...) do { } while (0)
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095)
#define WRITE_ONCE(a, b) ((a) = (b))
#define writel(v, a) (*(volatile u32 *)(a) = (v))
#define T41_MAX_IRQS_PER_DEVICE 4
#define T41_IRQ_SLOT_IRQ_OFF 12
#define TX_ISP_ABI_EXTENDED_SUBDEV_IRQDEV_OFFSET 0x84
#define TX_ISP_ABI_EXTENDED_SUBDEV_BASE_OFFSET 0x120
struct clk;
static int held, bad, depth, waits, clk_on, t41_isr_enable_live;
static char at[64];
static void err(const char *w) { bad = 1; printf("%s: %s with %d lock(s) held\n", at, w, held); }
static void disable_irq_nosync(unsigned int irq) { if (irq != 21) err("wrong irq"); depth++; }
static void synchronize_irq(unsigned int irq) { if (held || irq != 21 || !depth) err("synchronize_irq"); waits++; }
static void private_disable_irq(unsigned int irq) { if (held) err("disable_irq"); depth++; synchronize_irq(irq); }
static void private_enable_irq(unsigned int irq) { (void)irq; depth--; }
static int32_t __private_spin_lock_irqsave(uintptr_t l, uintptr_t fl) { (void)l; (void)fl; held++; return 0; }
static int32_t private_spin_unlock_irqrestore(void *l, unsigned long fl) { (void)l; (void)fl; held--; return 0; }
static void clk(int d) { if (held) err("clk_prepare/unprepare"); clk_on += d; }
#define private_clk_prepare_enable(c) ((void)(c), clk(1))
#define private_clk_disable_unprepare(c) ((void)(c), clk(-1))
static bool t41_kernel_data_ptr(const void *p) { return p != NULL; }
static u32 regs[0x40000], vicbuf[0x200], corebuf[0x200], sdbuf[0x200], ivdcbuf[0x200];
static int tx_isp_vic_platform_device;
#define private_platform_get_drvdata(p) ((uintptr_t)vicbuf)
static int quiesced;
static void t41_ivdc_quiesce(void *p, const char *why) { (void)p; (void)why; if (!depth || !waits) err("quiesce before the wait"); quiesced++; }
static int64_t ivdc_core_ops_init(uintptr_t sd, uintptr_t arg) { (void)sd; (void)arg; return 0; }
struct t41_ivdc_irq_priv { u32 lock; u32 state; };
#include "src.inc"
#define T(c) do { if (!(c)) { printf("%s: line %d: %s\n", at, __LINE__, #c); bad = 1; } } while (0)
static void start(const char *n) { strcpy(at, n); waits = 0; depth = 0; }
int main(void)
{
	struct t41_vic_irq_gate *g = (void *)vicbuf;
	struct t41_subdev_irq_view *c = (void *)corebuf;
	struct t41_ivdc_irq_sd *s = (void *)sdbuf;
	struct t41_ivdc_irq_priv pr = { 0, 2 };
	static void *clks[2] = { regs, regs };

	start("tx_vic_disable_irq");
	g->irq[0] = 21; g->irq_enabled[0] = 1; g->disable_irq = (void *)tx_isp_disable_irq; g->regs = regs;
	tx_vic_disable_irq(0); T(waits == 1 && depth == 1 && !g->irq_enabled[0] && !held);
	tx_vic_disable_irq(0); T(waits == 1 && depth == 1);
	start("isp_interrupts_disable");
	c->irqdev.irq[0] = 21; c->irqdev.irq_enabled[0] = 1; c->irqdev.disable_irq = (void *)tx_isp_disable_irq; c->base = regs;
	isp_interrupts_disable((uintptr_t)c, 0); T(waits == 1 && depth == 1 && !c->irqdev.irq_enabled[0] && !held);
	isp_interrupts_disable((uintptr_t)c, 0); T(waits == 1 && depth == 1);
	start("ivdc_disable_irq");
	((u32 *)&s->irqdev)[3] = 21; s->irqdev.enabled = 1; s->irqdev.disable_irq = (void *)tx_isp_disable_irq; s->priv = &pr;
	ivdc_disable_irq(s); T(waits == 1 && depth == 1 && !s->irqdev.enabled && !held);
	ivdc_disable_irq(s); T(waits == 1 && depth == 1);
	start("ivdc_slake_module");	/* the raw offsets of this function are moved to free words of the two buffers */
	s->irqdev.enabled = 1; *(void **)((char *)s + 0x300) = ivdcbuf; *(void **)((char *)s + 0x308) = clks; *(int *)((char *)s + 0x310) = 2;
	ivdcbuf[0x1b0 / 4] = 2; clk_on = 2;
	ivdc_slake_module((uintptr_t)s); T(waits == 1 && depth == 1 && quiesced == 1 && !clk_on && ivdcbuf[0x1b0 / 4] == 1 && !held);
	start("ivdc_activate_module");
	pr.state = 1; s->clocks = (void *)clks; s->clk_num = 2;
	ivdc_activate_module(s); T(clk_on == 2 && pr.state == 2 && !held);
	return bad;
}
C
run() {
	{ for h in 'struct t41_irq_slots {' 'struct t41_vic_irq_gate {' 'struct t41_ivdc_irqdev {' 'struct t41_ivdc_irq_sd {' \
		'struct t41_irq_device_view {' 'struct t41_subdev_irq_view {' 'static void t41_irq_slot_sync(' \
		'int32_t tx_isp_disable_irq(' 'void *tx_vic_disable_irq(' 'int32_t isp_interrupts_disable(' 'int32_t ivdc_disable_irq('; do fn "$1" "$h"; done
	  sed -n '/^int32_t ivdc_activate_module(struct t41_ivdc_irq_sd \*sd)$/,/^}/p' "$1"
	  fn "$1" 'int32_t ivdc_slake_module(' | sed 's/ + 0x10c)/ + 0x300)/; s/ + 0xf4)/ + 0x308)/; s/ + 0xf8)/ + 0x310)/'; } > "$W/src.inc"
	$CC -std=gnu99 -no-pie -O1 -w -I"$W" -o "$W/t" "$W/main.c" 2> "$W/cc.log" || { head -5 "$W/cc.log"; echo "check_t41_irq_disable_2597: does not build"; return 1; }
	timeout 20 "$W/t"
}
run "$f" || { echo "check_t41_irq_disable_2597: FAILED"; exit 1; }
echo "check_t41_irq_disable_2597: ok (5 paths: no disable_irq / synchronize_irq / clk_prepare under a spinlock)"
[ $mut = 1 ] || exit 0
n=0
while IFS= read -r m; do
	n=$((n + 1)); sed "$m" "$f" > "$W/m.c"
	cmp -s "$f" "$W/m.c" && { echo "check_t41_irq_disable_2597: mutant $n did not apply"; exit 1; }
	run "$W/m.c" > "$W/o" && { echo "check_t41_irq_disable_2597: mutant $n survived"; exit 1; }
	grep -q 'does not build' "$W/o" && { echo "check_t41_irq_disable_2597: mutant $n does not build"; cat "$W/o"; exit 1; }
done <<'M'
s/^    disable_irq_nosync(irq);/    private_disable_irq(irq);/
s/^        synchronize_irq(irq);/        (void)irq;/
s/^        t41_irq_slot_sync((uintptr_t)gate->lock, channel);/        ;/
s/^        t41_irq_slot_sync((uintptr_t)&subdev->irqdev, 0);/        ;/
s/^        t41_irq_slot_sync((uintptr_t)&sd->irqdev, 0);/        ;/
s/^\t\t\tt41_irq_slot_sync((uintptr_t)&isd->irqdev, 0);/\t\t\t;/
/^\tclks = .*outside the lock/i\	__private_spin_lock_irqsave(0, 0);
/^\t\/\* #2597 beyond vendor: clk_prepare/i\	__private_spin_lock_irqsave(0, 0);
M
echo "check_t41_irq_disable_2597: $n mutants die"
