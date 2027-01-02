#!/bin/sh
# check_t31_irq_gate_1902.sh [--mutate] [driver dir]   (Lu-Fi/openimp#1902)
# Host model of the T31 IRQ disable-depth gate: the gate block, tx_isp_request_irq and tx_isp_free_irq are
# cut out of driver/t31/tx_isp_subdev.c and run against a model of the kernel line state (actions, depth,
# IRQ_NOAUTOEN on the first action, "Unbalanced enable" count).  Freeing one holder of a shared line must
# keep the gate state of the remaining holder; the last free must release the table slot.
# openimp #2035 A13: the line is masked without waiting (VIC lock held) and in one step with the gate state.
# --mutate: five mutants must fail the model.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
f=$d/tx_isp_subdev.c
n=check_t31_irq_gate_1902
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
cat > "$t/model.h" <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#define NIRQ 64
#define IRQ_NOAUTOEN 1
#define IRQF_SHARED 0x80
#define KERNEL_VERSION(a, b, c) (((a) << 16) + ((b) << 8) + (c))
#define LINUX_VERSION_CODE KERNEL_VERSION(3, 10, 14)
#define EINVAL 22
#define EBUSY 16
typedef int irqreturn_t;
typedef struct { int v; } atomic_t;
#define atomic_set(a, x) ((a)->v = (x))
static int atomic_xchg(atomic_t *a, int x) { int o = a->v; a->v = x; return o; }
#define DEFINE_SPINLOCK(l) int l
static int held, badline;	/* spinlocks held; line changes that are not one step with the state (#2035) */
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 0, held++)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f), held--)
#define pr_info(...) ((void)0)
#define pr_err(...) ((void)0)
#define isp_printf(...) ((void)0)
struct platform_device { int irq; struct { int x; } dev; };
struct tx_isp_irq_info { int irq; void *handler; void *data; };
struct irq_data { int line; };
static struct { int actions, depth, noautoen; struct irq_data d; } L[NIRQ];
static int unbalanced;
#define dev_name(d) "model"
static int platform_get_irq(struct platform_device *p, int i) { (void)i; return p->irq; }
static void irq_set_status_flags(int irq, int f) { (void)f; L[irq].noautoen = 1; }
static void irq_clear_status_flags(int irq, int f) { (void)f; L[irq].noautoen = 0; }
static irqreturn_t isp_irq_handle(int irq, void *dev) { (void)irq; (void)dev; return 0; }
static int request_threaded_irq(int irq, irqreturn_t (*h)(int, void *), void *th, int fl, const char *nm, void *dev)
{
	(void)h; (void)th; (void)fl; (void)nm; (void)dev;
	if (!L[irq].actions++)		/* first action: __setup_irq sets the depth */
		L[irq].depth = L[irq].noautoen ? 1 : 0;
	return 0;
}
static void free_irq(int irq, void *dev) { (void)dev; L[irq].actions--; }	/* depth stays */
static void enable_irq(int irq) { badline += !held; if (!L[irq].depth) unbalanced++; else L[irq].depth--; }
static int sleeps;		/* disable_irq() waits for the handler: not under a spinlock (#2035 A13) */
static void disable_irq(int irq) { sleeps += held > 0; badline += !held; L[irq].depth++; }
static void disable_irq_nosync(int irq) { badline += !held; L[irq].depth++; }
static struct irq_data *irq_get_irq_data(int irq) { L[irq].d.line = irq; return &L[irq].d; }
static bool irqd_irq_disabled(struct irq_data *d) { return L[d->line].depth > 0; }
M
cat > "$t/main.c" <<'M'
static int fails;
#define EXPECT(c, msg) do { if (!(c)) { printf("  FAIL %s (line %d)\n", msg, __LINE__); fails++; } } while (0)
int main(void)
{
	struct platform_device pa = { .irq = 37 }, pb = { .irq = 37 }, pc;
	struct tx_isp_irq_info a, b, c;
	int i;

	/* 1: the issue sequence: A + B on one line, gated, free A, enable for B */
	tx_isp_request_irq(&pa, &a);
	tx_isp_request_irq(&pb, &b);
	EXPECT(L[37].depth == 1, "two holders leave depth 1");
	tx_isp_free_irq(&a);
	t31_irq_gate_enable(37);
	EXPECT(L[37].depth == 0, "enable after freeing one holder unmasks the line");
	/* 2: no double disable / enable for the remaining holder */
	t31_irq_gate_disable(37); t31_irq_gate_disable(37);
	EXPECT(L[37].depth == 1, "disable stays at depth 1");
	t31_irq_gate_enable(37); t31_irq_gate_enable(37);
	EXPECT(L[37].depth == 0 && !unbalanced, "enable is balanced");
	/* 3: free a holder of a live line, then request it again (live shared line) */
	tx_isp_request_irq(&pa, &a);
	EXPECT(L[37].depth == 1, "request on a live line gates it");
	tx_isp_free_irq(&a);
	t31_irq_gate_enable(37);
	EXPECT(L[37].depth == 0 && !unbalanced, "line live again for the remaining holder");
	tx_isp_free_irq(&b);
	/* 4: last free releases the slot: more lines than slots, one after the other */
	for (i = 40; i < 40 + 2 * T31_IRQ_GATES; i++) {
		pc.irq = i;
		tx_isp_request_irq(&pc, &c);
		t31_irq_gate_enable(i); t31_irq_gate_enable(i);
		EXPECT(L[i].depth == 0, "line unmasked");
		tx_isp_free_irq(&c);
	}
	/* 5: like tx_vic_disable_irq, under the VIC lock */
	pc.irq = 38;
	tx_isp_request_irq(&pc, &c);
	t31_irq_gate_enable(38);
	badline = 0; held++; t31_irq_gate_disable(38); held--;
	EXPECT(L[38].depth == 1 && !sleeps, "no disable_irq() under a spinlock");
	t31_irq_gate_enable(38); t31_irq_gate_disable(38); tx_isp_free_irq(&c);
	EXPECT(!badline, "state and line change in one step under the gate lock");
	EXPECT(!unbalanced, "no unbalanced enable (slot released by the last free)");
	return fails ? 1 : 0;
}
M
build() {	# $1 = source, $2 = name
	{
		echo '#include "model.h"'
		awk '/^#define T31_IRQ_GATES /{p=1} /^\/\* Binary Ninja interrupt handlers/{p=0} p' "$1"
		awk '$0 == "int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info)" {p=1} p {print} p && /^}/ {exit}' "$1"
		awk '$0 == "void tx_isp_free_irq(struct tx_isp_irq_info *irq_info)" {p=1} p {print} p && /^}/ {exit}' "$1"
		cat "$t/main.c"
	} > "$t/$2.c"
	${HOSTCC:-cc} -O1 -Wall -Wno-unused-function -o "$t/$2" "$t/$2.c" 2> "$t/$2.err" || { cat "$t/$2.err"; return 2; }
	"$t/$2"
}
grep -q 't31_irq_gate_hold(irq_num);' "$f" && grep -q 't31_irq_gate_release(irq_info->irq);' "$f" || {
	echo "$n: tx_isp_request_irq / tx_isp_free_irq must count the holders of the line"; exit 1; }
build "$f" real; rc=$?
[ $rc = 0 ] || { echo "$n: FAIL (model rc=$rc)"; exit 1; }
if [ $mut = 1 ]; then
	m=0
	for k in 1 2 3 4 5; do
		case $k in
		1) sed 's/t31_irq_gate\[i\]\.holders++;/;/' "$f" > "$t/m.c";;			# never counts: old forget
		2) sed 's/if (!t31_irq_gate\[i\]\.holders) {/if (0) {/' "$f" > "$t/m.c";;	# slot never released
		3) sed 's/t31_irq_gate\[i\]\.holders--;/t31_irq_gate[i].holders = 0;/' "$f" > "$t/m.c";;	# first free forgets
		4) sed 's/disable_irq_nosync(irq);/disable_irq(irq);/' "$f" > "$t/m.c";;	# waits under the lock
		5) sed '/^static void t31_irq_gate_set/,/^}/{/spin_\(un\)\?lock/d}' "$f" > "$t/m.c";;	# not one step
		esac
		cmp -s "$f" "$t/m.c" && { echo "$n: mutant $k did not apply"; exit 1; }
		if build "$t/m.c" mut$k > /dev/null; then echo "$n: mutant $k survived"; m=1; fi
	done
	[ $m = 0 ] || exit 1
	echo "$n: ok (model 5 sequences, 5/5 mutants die)"
else
	echo "$n: ok"
fi
