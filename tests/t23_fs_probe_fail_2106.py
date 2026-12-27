#!/usr/bin/env python3
"""t23_fs_probe_fail_2106.py [--mutate] [driver/t23] (openimp #2106)

Runs the T23 frame source probe with a failing misc_register on channel 0, 1 and 2 (and a failing
kmalloc / clk_get), taken unchanged out of tx_isp_t23_core.c together with the subdev init, the channel
deinit and the unwind it calls.  After each failure nothing may be left: device nodes, memory, clock
references, pads, drvdata.  A node must be gone before its memory is freed.  The oracle spec
t23_vfp_oracle/tx_isp_fs_probe.spec compares the paths where stock and ours are equal; stock leaves
channel 0 registered in freed memory here, so there is nothing to compare against.
32-bit build without a C library: the records hold 32-bit addresses.
--mutate: every listed change of the driver source has to fail.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
FUNCS = ('isp_subdev_init_clks', 'regtrace_t23_subdev_init_pads', 'tx_isp_subdev_init', 'regtrace_t23_release_subdev_clks_safe',
         'regtrace_t23_release_subdev_pads_safe', 'regtrace_t23_release_subdev_safe', 'regtrace_t23_probe_unwind',
         '__vb2_queue_cancel', '__vb2_queue_free', 'tx_isp_frame_chan_deinit', 'tx_isp_fs_probe')

HEAD = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "tx_isp/tx_isp_subdev_abi.h"
typedef uint8_t u8; typedef uint32_t u32;
#define BUILD_BUG_ON(c) ((void)sizeof(char[1 - 2 * !!(c)]))
#define printk(...) ((void)0)
#define __iomem
#define GFP_KERNEL 0
#define IORESOURCE_MEM 0
#define EINVAL 22
#define ENOMEM 12
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095)
#define resource_size(r) 0
struct platform_device { const char *name; struct { void *platform_data; } dev; void *drvdata; };
struct miscdevice; struct tx_isp_subdev; struct tx_isp_frame_channel; struct mutex; struct completion; struct clk;
typedef struct { int x; } spinlock_t; typedef struct { int x; } wait_queue_head_t;
struct lock_class_key { int x; }; struct resource { int start; };
struct file_operations { int x; };
static struct file_operations isp_framesource_fops;
static struct lock_class_key t23_vfp_q_key, t23_vfp_chan_key;
static unsigned char fs_subdev_ops[20], fs_channel_ops[108];
static const char t23_pf_52[] = "", t23_pf_53[] = "";

static __attribute__((noreturn)) void quit(int rc) { for (;;) __asm__ volatile("int $0x80" : : "a"(1), "b"(rc)); }
static void put(const char *s) { int n = 0, r; while (s[n]) n++; __asm__ volatile("int $0x80" : "=a"(r) : "0"(4), "b"(1), "c"(s), "d"(n) : "memory"); }
static const char *at = "";
static int bad;
#define OK(c) do { if (!(c)) { put(at); put(": " #c "\n"); bad = 1; } } while (0)
void *memset(void *d, int c, size_t n) { volatile u8 *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { volatile u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
static int sprintf(char *d, const char *f, int v) { while (*f != '%') *d++ = *f++; *d++ = '0' + v; *d = 0; return 0; }

/* memory: every block on its own, filled with rubbish at both ends of its life */
static u8 pool[64 * 4096] __attribute__((aligned(16)));
static struct { u32 len; int live; } blk[64];
static struct { u32 a; char name[12]; } node[8];
static int nblk, km_n, km_fail, misc_n, misc_fail, clk_n, clk_fail, clk_refs, wild;
static void *private_kmalloc(size_t n, int f)
{
	(void)f;
	if (km_n++ == km_fail)
		return 0;
	OK(n && n <= 4096 && nblk < 64);
	blk[nblk].len = n; blk[nblk].live = 1;
	return memset(pool + 4096 * nblk++, 0xa5, n);
}
static void private_kfree(const void *p)
{
	u32 o = (u32)p - (u32)pool, i;

	if (!p)
		return;
	OK(o < sizeof(pool) && !(o & 4095) && blk[o >> 12].live);
	if (o >= sizeof(pool))
		return;
	for (i = 0; i < 8; i++)
		OK(!node[i].a || (node[i].a - (u32)pool) >> 12 != o >> 12);	/* node in freed memory */
	blk[o >> 12].live = 0;
	memset(pool + (o & ~4095u), 0xdd, blk[o >> 12].len);
}
static int private_misc_register(struct miscdevice *m)
{
	u32 *w = (u32 *)m, i;

	if (misc_n++ == misc_fail)
		return -16;
	for (i = 0; i < 8 && node[i].a; i++) ;
	node[i].a = (u32)m;
	memcpy(node[i].name, (void *)w[1], 12);
	return 0;
}
static void private_misc_deregister(struct miscdevice *m)
{
	int i;

	for (i = 0; i < 8; i++)
		if (node[i].a == (u32)m) { node[i].a = 0; return; }
	OK(!"a node that was never registered is taken away");
}
static struct clk *private_clk_get(uintptr_t d, uintptr_t n) { (void)d; (void)n; if (clk_n++ == clk_fail) return (void *)-2; clk_refs++; return (void *)(0x1000 + 16 * clk_n); }
static void private_clk_put(struct clk *c) { OK((u32)c > 0x1000 && (u32)c < 0x2000); clk_refs--; }
static int private_clk_set_rate(struct clk *c, int r) { (void)c; (void)r; return 0; }
static void private_clk_disable(struct clk *c) { (void)c; wild++; }
static void free_irq(unsigned int i, void *d) { (void)i; (void)d; wild++; }
static void private_iounmap(void *p) { (void)p; wild++; }
static struct resource *platform_get_resource(struct platform_device *p, int t, int n) { (void)p; (void)t; (void)n; return 0; }
static void private_release_mem_region(int a, int b) { (void)a; (void)b; wild++; }
static void isp_printf() { }
static void private_spin_lock_init(spinlock_t *l) { (void)l; }
static void private_raw_mutex_init(struct mutex *m, const char *n, void *k) { (void)m; (void)n; (void)k; }
static void private_init_waitqueue_head(wait_queue_head_t *w) { (void)w; }
static void private_init_completion(struct completion *c) { (void)c; }
static void private_wake_up_all(wait_queue_head_t *w) { (void)w; }
static void __private_spin_lock_irqsave(void *l, unsigned long *f) { (void)l; (void)f; }
static void private_spin_unlock_irqrestore(void *l, unsigned long f) { (void)l; (void)f; }
static int tx_isp_send_event_to_remote(void *p, u32 e, void *a) { (void)e; (void)a; OK(((u32)p - (u32)pool) >> 12 < 64 && blk[((u32)p - (u32)pool) >> 12].live); return 0; }
static void frame_chan_event(void) { }
static void regtrace_t23_capture_sensor_subdev(uintptr_t a, uintptr_t b, uintptr_t c) { (void)a; (void)b; (void)c; }
static void tx_isp_subdev_init_link_record(void *p) { (void)p; }
static int tx_isp_subdev_deinit(uintptr_t sd) { *(u32 *)(sd + TX_ISP_ABI_LEGACY_SUBDEV_OPS_OFFSET) = 0; return 0; }
static void private_platform_set_drvdata(struct platform_device *p, void *d) { p->drvdata = d; }
#define platform_set_drvdata private_platform_set_drvdata
'''

MAIN = r'''
static const u8 pads[] = { 2, 1, 2, 1, 2, 1 };
static int clks[] = { 1, 0xffff, 2, 100 };
static struct { u8 type, p0[3], clks_num, p1[3]; void *clks; u8 pads_num, p2[3]; const void *pads; } pdata = { 1, {0}, 2, {0}, clks, 3, {0}, pads };
static struct platform_device pdev = { "isp-fs", { &pdata }, 0 };

static int probe(const char *what, int misc, int km, int clk)
{
	int i, ret, n = 0, live = 0;

	at = what; misc_n = km_n = clk_n = 0; misc_fail = misc; km_fail = km; clk_fail = clk;
	ret = tx_isp_fs_probe(&pdev);
	for (i = 0; i < 8; i++) n += node[i].a != 0;
	for (i = 0; i < nblk; i++) live += blk[i].live;
	OK(!wild);
	if (ret) {
		OK(n == 0); OK(live == 0); OK(clk_refs == 0); OK(!pdev.drvdata);
	} else {
		OK(n == 3); OK(live == 4); OK(clk_refs == 2); OK(pdev.drvdata);	/* fs, clocks, pads, channels */
		for (i = 0; i < 3; i++) OK(node[i].name[9] == '0' + i);
	}
	return ret;
}

void _start(void)
{
	__asm__ volatile("andl $-16, %esp");
	OK(probe("channel 0 fails", 0, -1, -1) == -2); OK(misc_n == 1);
	OK(probe("channel 1 fails", 1, -1, -1) == -2); OK(misc_n == 2);
	OK(probe("channel 2 fails", 2, -1, -1) == -2); OK(misc_n == 3);
	OK(probe("no device memory", -1, 0, -1) == -12);
	OK(probe("no channel memory", -1, 3, -1) == -12); OK(misc_n == 0);
	OK(probe("second clock fails", -1, -1, 1) == -12); OK(misc_n == 0);
	OK(probe("probe after the failures", -1, -1, -1) == 0);
	quit(bad);
}
'''

UNWIND_IF = '\t\tif (FC32(chan, 0x2d0) != 0)\n\t\t\ttx_isp_frame_chan_deinit('
LOOP = '\twhile (--i >= 0) {\n\t\tchan = FC32(fs, 0xdc) + i * 0x2ec;\n'
MUT = [
    ('no channel is undone', 'while (--i >= 0) {\n\t\tchan = FC32(fs, 0xdc)', 'while (0) {\n\t\tchan = FC32(fs, 0xdc)'),
    ('channel 0 is skipped (stock)', 'while (--i >= 0) {\n\t\tchan = FC32(fs, 0xdc)', 'while (--i > 0) {\n\t\tchan = FC32(fs, 0xdc)'),
    ('the failed channel is undone too', LOOP + UNWIND_IF, LOOP.replace('while (--i >= 0)', 'for (; i >= 0; i--)') + UNWIND_IF.replace('FC32(chan, 0x2d0) != 0', '1')),
    ('state word test inverted', UNWIND_IF, UNWIND_IF.replace('!= 0', '== 0')),
    ('node stays', '\tprivate_misc_deregister((struct miscdevice *)c);\n\t__vb2', '\t__vb2'),
    ('channel block leaks', '\tprivate_kfree((void *)FC32(fs, 0xdc));\nfree_sd:', 'free_sd:'),
    ('channel block freed first', 'err_unwind:', 'err_unwind: private_kfree((void *)FC32(fs, 0xdc));'),
    ('no unwind of clocks and pads', '\tregtrace_t23_probe_unwind(pdev, (unsigned char *)fs);\nfree_fs:', 'free_fs:'),
    ('device block leaks', 'free_fs:\n\tprivate_kfree((void *)fs);', 'free_fs:'),
    ('failure is ignored', 'ret = -2;\n\t\t\t\tgoto err_unwind;', 'ret = -2;'),
    ('failure returns 0', 'ret = -2;\n\t\t\t\tgoto err_unwind;', 'ret = 0;\n\t\t\t\tgoto err_unwind;'),
    ('no channel memory skips the unwind', 'ret = -12;\n\t\t\tgoto free_sd;', 'ret = -12;\n\t\t\tgoto free_fs;'),
    ('clocks stay', '        private_clk_put(clk);\n    }\n    private_kfree((void *)clk_ptr);', '    }\n    private_kfree((void *)clk_ptr);'),
    ('clock table leaks', '    }\n    private_kfree((void *)clk_ptr);', '    }'),
    ('pads leak', '    private_kfree(outpads);\n    private_kfree(inpads);\n    pads->outpads = NULL;', '    pads->outpads = NULL;'),
    ('drvdata points to freed memory', '    tx_isp_subdev_deinit((uintptr_t)sd);\n    platform_set_drvdata(pdev, NULL);', '    tx_isp_subdev_deinit((uintptr_t)sd);'),
]


def one(pat, src, what):
    m = re.findall(pat, src, re.M | re.S)
    if len(m) != 1:
        raise SystemExit('t23_fs_probe_fail_2106: %s found %d times' % (what, len(m)))
    return m[0]


def build(src):
    out = [HEAD]
    out += re.findall(r'^#define (?:REGTRACE_TX_ISP_\w+|FC32|FCS32|FC8|FC_BAD|T23_VBQ_\w+)(?:\([a-z, ]*\))?[ \t]+[^\n]*\n', src, re.M)
    for s in ('t23_vb2_list', 't23_vb2_queue_view', 't23_vb2_buffer_view', 'tx_isp_irq_info', 't23_subdev_pad_state'):
        out.append(one(r'^struct %s \{.*?\};[^\n]*\n' % s, src, s))
    out += [one(r'^(?:static )?(?:int|int32_t|void) %s\([^;{]*\)\s*\{.*?^\}\n' % f, src, f) for f in FUNCS]
    return '\n'.join(out) + MAIN


def run(src, d, tmp):
    c, x = os.path.join(tmp, 'p.c'), os.path.join(tmp, 'p')
    with open(c, 'w') as f:
        f.write(build(src))
    r = subprocess.run([os.environ.get('CC', 'gcc'), '-m32', '-std=gnu99', '-O1', '-w', '-fpermissive', '-ffreestanding', '-fno-builtin', '-fno-pic', '-no-pie', '-fno-stack-protector',
                        '-fno-strict-aliasing', '-mno-sse', '-nostdlib', '-static', '-I', os.path.join(d, '..', 'include'), '-o', x, c], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('t23_fs_probe_fail_2106: compile failed\n' + r.stderr[:2500])
    r = subprocess.run([x], capture_output=True, text=True, timeout=60)
    return None if r.returncode == 0 else (r.stdout or 'rc %d' % r.returncode)


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    d = a[0] if a else os.path.join(HERE, '..', 'driver', 't23')
    src = open(os.path.join(d, 'tx_isp_t23_core.c')).read()
    with tempfile.TemporaryDirectory() as tmp:
        e = run(src, d, tmp)
        if e:
            print('t23_fs_probe_fail_2106: FAIL\n' + e[:1500])
            return 1
        if '--mutate' in sys.argv:
            for name, x, y in MUT:
                if src.count(x) != 1:
                    print('t23_fs_probe_fail_2106: mutant "%s" applies %d times' % (name, src.count(x)))
                    return 1
                e = run(src.replace(x, y), d, tmp)
                if not e:
                    print('t23_fs_probe_fail_2106: mutant "%s" survived' % name)
                    return 1
                if os.environ.get('V'):
                    print('%-36s %s' % (name, e.splitlines()[0]))
            print('t23_fs_probe_fail_2106: %d mutants killed' % len(MUT))
    print('t23_fs_probe_fail_2106: ok (misc_register fails on channel 0, 1, 2; memory; clock)')
    return 0


sys.exit(main())
