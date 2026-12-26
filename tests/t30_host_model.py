# t30_host_model.py (imported by the t30_*_host.py guards): runs the real text of driver/t30 functions on the host.
#   fn(name, [src])      text of the LAST definition of NAME (static line .. closing brace)
#   main(name, prog, mutants)   prog(text -> C source) is built and run; every mutant (what, old, new) of the
#                        extracted text must apply, build and fail (always run, no --mutate switch needed)
import os, re, shutil, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__))
F30 = os.path.join(H, "../driver/t30/tx_isp_t30_recovered.c")


def fn(name, src=F30):
	t = open(src).read()
	hits = [m for m in re.finditer(r"^(?:[A-Za-z][^\n;={}]*\*\n|[A-Za-z][^\n;={}]*\b)%s\([^;{}]*\)\n\{\n.*?^\}\n" % re.escape(name), t, re.M | re.S)]
	if not hits:
		sys.exit("%s: function %s not found" % (os.path.basename(sys.argv[0]), name))
	return hits[-1].group(0)


def run(src, d):
	c, o = os.path.join(d, "a.c"), os.path.join(d, "a")
	open(c, "w").write(src)
	cc = subprocess.run([os.environ.get("HOSTCC", "cc"), "-std=gnu99", "-O1", "-w", "-fno-pie", "-no-pie", "-o", o, c], capture_output=True, text=True)
	if cc.returncode:
		return -1, cc.stderr
	try:
		r = subprocess.run([o], capture_output=True, text=True, timeout=20)
	except subprocess.TimeoutExpired:
		return 99, "timeout (endless loop)"
	return r.returncode, r.stdout + r.stderr


def main(name, prog, text, mutants):
	if not shutil.which(os.environ.get("HOSTCC", "cc")):
		print("%s: SKIP (no cc)" % name); return
	with tempfile.TemporaryDirectory() as d:
		rc, out = run(prog(text), d)
		if rc:
			print(out[:3000]); sys.exit("%s: FAIL" % name)
		for what, old, new in mutants:
			if text.count(old) < 1:
				sys.exit("%s: mutant not applied: %s" % (name, what))
			rc, out = run(prog(text.replace(old, new)), d)
			if rc == -1:
				print(out[:1500]); sys.exit("%s: mutant does not build: %s" % (name, what))
			if rc == 0:
				sys.exit("%s: mutant survived: %s" % (name, what))
	print("%s: PASS (%d/%d mutants fail)" % (name, len(mutants), len(mutants)))


KSTUB = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <errno.h>
#define ENOIOCTLCMD 515
#define ERESTARTSYS 512
#define BUILD_BUG_ON(x) ((void)0)
#define IS_ERR(p) ((unsigned long)(p) >= (unsigned long)-4095)
#define IS_ERR_OR_NULL(p) (!(p) || IS_ERR(p))
#define PTR_ERR(p) ((long)(p))
#define BIT(n) (1u << (n))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
#define __iomem
#define __user
#define GFP_KERNEL 0
#define KERN_INFO ""
#define KERN_ERR ""
#define printk(...) ((void)0)
#define pr_debug(...) ((void)0)
#define pr_info(...) ((void)0)
#define pr_err(...) ((void)0)
#define pr_warn(...) ((void)0)
#define WARN_ONCE(c, ...) (!!(c))
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
struct list_head { struct list_head *next, *prev; };
#define INIT_LIST_HEAD(l) ((l)->next = (l)->prev = (l))
#define list_entry(p, t, m) container_of(p, t, m)
#define list_first_entry(h, t, m) list_entry((h)->next, t, m)
#define list_empty(h) ((h)->next == (h))
#define list_for_each_entry(p, h, m) for (p = list_entry((h)->next, __typeof__(*p), m); &p->m != (h); p = list_entry(p->m.next, __typeof__(*p), m))
static inline void list_add_tail(struct list_head *n, struct list_head *h) { n->prev = h->prev; n->next = h; h->prev->next = n; h->prev = n; }
static inline void list_del(struct list_head *e) { e->next->prev = e->prev; e->prev->next = e->next; e->next = e->prev = (void *)0x100100; }
static int bad;
#define CK(c, ...) do { if (!(c)) { printf(__VA_ARGS__); printf(" (line %d)\n", __LINE__); bad++; } } while (0)
"""
