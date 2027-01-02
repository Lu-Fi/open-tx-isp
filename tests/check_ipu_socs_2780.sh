#!/bin/sh
# check_ipu_socs_2780.sh [--mutate] [driver/ipu]   (openimp #2780, #2640)
# Host model of ipu_probe and ipu_start of the kernel-7 IPU driver: it binds on T10, T20, T23 and T31, the ahb1 clock may
# be missing everywhere but on the T31, no register is touched with a gated clock, the clocks are balanced, and a signal
# never ends a started op (STOP / RESET into a running engine hangs the SoC); a timeout still resets and tries again.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/ipu}; f=$d/t31_ipu.c; n=check_ipu_socs_2780
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
cat > "$t/head.c" <<'M'
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IS_ERR(p) ((unsigned long)(p) >= (unsigned long)-4095)
#define PTR_ERR(p) ((long)(p))
#define ERR_PTR(e) ((void *)(long)(e))
#define printk(...) ((void)0)
#define printk_ratelimited(...) ((void)0)
#define dev_err(...) ((void)0)
#define IPU_DEBUG(...) ((void)0)
#define IPU_T31_AHB1 1
#define IPU_DONE_TIMEOUT_MS 100
#define IPU_WEDGE_STREAK_FUSE 16
#define MISC_DYNAMIC_MINOR 255
#define IORESOURCE_MEM 0
#define IRQF_SHARED 0
#define GFP_KERNEL 0
#define msecs_to_jiffies(x) (x)
struct clk { int on, got; };
struct device { const char *of_node; void *drv; };
struct resource { unsigned long start, end; };
struct platform_device { struct device dev; const char *name; };
struct file_operations { int x; };
struct miscdevice { int minor; const char *name; struct file_operations *fops; };
struct mutex { int x; }; struct completion { int x; };
struct ipu_buf_info { int x; };
static struct file_operations ipu_ops;
static struct clk c_ipu, c_ahb1;
static int has_ahb1, bad, running, resets, timeouts, misc_rc, irq_on;
static struct resource res = { 0x13080000, 0x13087fff };
static void *kzalloc(unsigned long n, int g) { (void)g; return calloc(1, n); }
#define kfree free
#define mutex_init(x) ((void)(x))
#define init_completion(x) ((void)(x))
#define INIT_COMPLETION(x) ((void)(x))
#define complete(x) ((void)(x))
#define platform_get_resource(p, t, i) (&res)
#define request_mem_region(a, b, c) (&res)
#define release_mem_region(a, b) ((void)0)
#define resource_size(r) ((r)->end - (r)->start + 1)
#define ioremap(a, b) ((void *)1)
#define iounmap(a) ((void)0)
#define platform_get_irq(p, i) 6
static int ipu_irq_handler;
#define request_irq(a, b, c, e, g) ((void)ipu_irq_handler, irq_on++, 0)
#define free_irq(a, b) (irq_on--)
#define misc_register(m) (misc_rc)
#define dev_set_drvdata(x, v) ((x)->drv = (v))
#define of_device_is_compatible(n, c) (!strcmp(n, c))
static struct clk *clk_get(struct device *dev, const char *s)
{
	struct clk *c = !strcmp(s, "ipu") ? &c_ipu : &c_ahb1;
	(void)dev;
	if (c == &c_ahb1 && has_ahb1 <= 0) return ERR_PTR(has_ahb1 ? has_ahb1 : -ENOENT);
	c->got++; return c;
}
static void clk_put(struct clk *c) { if (IS_ERR(c)) bad++; else if (c) c->got--; }
static int ipu_clk_on(struct clk *c) { if (IS_ERR(c)) bad++; else if (c) c->on++; return 0; }
static void ipu_clk_off(struct clk *c) { if (IS_ERR(c)) bad++; else if (c && --c->on < 0) bad++; }
static void touch(void) { if (!c_ipu.on || (has_ahb1 > 0 && !c_ahb1.on)) bad++; }
#define __stop_ipu() (touch(), bad += running)
#define __reset_ipu() (touch(), bad += running, resets++)
#define __start_ipu() (touch(), running = 1)
#define __clear_ipu_out_end() touch()
#define __ipu_enable_irq() touch()
#define __ipu_disable_irq() touch()
#define reg_write(i, o, v) touch()
#define reg_read(i, o) (touch(), 0)
struct jz_ipu;
static void ipu_dump_info(struct jz_ipu *i) { (void)i; }
/* a signal is pending all the time: the interruptible wait returns with the engine running */
#define wait_for_completion_interruptible_timeout(c, t) (-512)
static long wait_for_completion_timeout(struct completion *c, long t)
{
	(void)c; (void)t;
	running = 0;	/* done, or wedged: after 100 ms the recovery may reset it */
	if (timeouts) { timeouts--; return 0; }
	return 5;
}
M
cat > "$t/main.c" <<'M'
static int _ipu_program(struct jz_ipu *i, struct ipu_param *p) { (void)i; (void)p; touch(); return 0; }
static int probe(const char *compat, int ahb1, struct platform_device *pd)
{
	memset(pd, 0, sizeof(*pd)); pd->dev.of_node = compat; has_ahb1 = ahb1;
	c_ipu = c_ahb1 = (struct clk){ 0, 0 }; running = irq_on = 0;
	return ipu_probe(pd);
}
static int want(int ok, const char *s) { if (!ok) printf("  %s\n", s); return !ok; }
int main(void)
{
	static const char *soc[] = { "ingenic,t10-ipu", "ingenic,t20-ipu", "ingenic,t23-ipu", "ingenic,t31-ipu" };
	struct platform_device pd;
	struct ipu_param p;
	struct jz_ipu *i;
	int k, j, r = 0;

	memset(&p, 0, sizeof(p)); p.cmd = IPU_CMD_OSD;
	for (k = 0; k < 4; k++) {
		for (j = 0, i = 0; jz_ipu_of_match[j].compatible; j++) i = !strcmp(jz_ipu_of_match[j].compatible, soc[k]) ? (void *)1 : i;
		r |= want(!!i, soc[k]);
		r |= want(!probe(soc[k], k == 3, &pd), "probe"); if (r) return 1;
		i = pd.dev.drv;
		for (j = 0; j < 3; j++) r |= want(!ipu_start(i, &p), "op fails");
		timeouts = 1; resets = 0;
		r |= want(!ipu_start(i, &p) && resets == 2 && !timeouts, "no reset and second try after a timeout");
		r |= want(c_ipu.on == 1 && !c_ahb1.on, "clocks after the ops");
		misc_rc = -5;
		r |= want(probe(soc[k], k == 3, &pd) == -5 && !c_ipu.on && !c_ipu.got && !c_ahb1.on && !c_ahb1.got && !irq_on, "probe error path");
		misc_rc = 0;
		r |= want(probe(soc[k], -517, &pd) == -517 && !c_ipu.got, "deferred ahb1 clock");
	}
	r |= want(probe(soc[3], 0, &pd) == -ENOENT, "T31 without ahb1 is accepted");
	r |= want(!bad, "gated register access, STOP / RESET into a running op or wrong clock call");
	return r;
}
M
fn() { awk -v k="^static $2\\\\(" '$0 ~ k{p=1} p{print} p&&/^}/{exit}' "$1"; }
build() {	# $1 = source, $2 = name
	{
		cat "$t/head.c"
		awk '/^struct ipu_param$/{p=1} p{print} p&&/^};/{exit}' "$d/jz_ipu_v13.h"
		grep -E '^#define[ 	]+IPU_CMD_' "$d/jz_ipu_v13.h"
		grep -E '^#define[ 	]+IPU_[A-Z0-9_]+[ 	]+0x' "$d/jz_regs_v13.h"
		echo '#define __iomem'
		awk '/^struct jz_ipu \{/{p=1} p{print} p&&/^};/{exit}' "$d/jz_ipu_v13.h"
		echo 'static int _ipu_program(struct jz_ipu *i, struct ipu_param *p);'
		fn "$1" 'int ipu_start'; fn "$1" 'int ipu_get_ahb1'; fn "$1" 'int ipu_probe'
		echo 'struct of_device_id { const char *compatible; };'
		awk '/^static const struct of_device_id jz_ipu_of_match/{p=1} p{print} p&&/^};/{exit}' "$1"
		cat "$t/main.c"
	} > "$t/$2.c"
	${HOSTCC:-cc} -O1 -w -o "$t/$2" "$t/$2.c" 2> "$t/$2.err" || { head -5 "$t/$2.err"; return 2; }
	timeout 20 "$t/$2"
}
build "$f" real || { echo "$n: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$n: ok"; exit 0; }
k=0
for m in '/"ingenic,t10-ipu"/d' '/"ingenic,t20-ipu"/d' '/"ingenic,t23-ipu"/d' \
	's/wait_for_completion_timeout(&ipu->done_ipu/wait_for_completion_interruptible_timeout(\&ipu->done_ipu/' \
	's/^	ipu->ahb1_gate = NULL;.*/	;/' 's/PTR_ERR(ipu->ahb1_gate) != -ENOENT ||/0 ||/' \
	's/of_device_is_compatible(ipu->dev->of_node, "ingenic,t31-ipu")/0/' \
	'/the registers need them here/,/__reset_ipu/s/ret = ipu_clk_on(ipu->clk);/ret = 0;/' \
	'/the registers need them here/,/__reset_ipu/s/ret = ipu_clk_on(ipu->ahb1_gate);/ret = 0;/'; do
	k=$((k + 1)); sed "$m" "$f" > "$t/m.c"
	cmp -s "$f" "$t/m.c" && { echo "$n: mutant $k did not apply"; exit 1; }
	build "$t/m.c" "m$k" > "$t/m.out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "$n: mutant $k: rc $rc, not caught by the model"; cat "$t/m.out"; exit 1; }
done
echo "$n: ok ($k mutants die)"
