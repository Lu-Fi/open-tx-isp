#!/usr/bin/env python3
"""openimp #2107: T23 guards and stream-state lows, second part.
misc-ivdc checks, IVDC init timeout and the held-buffer release run on the host; the rest is checked in the source.
usage: t23_lows2_2107.py [--mutate]"""
import os, re, subprocess, sys, tempfile
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 't23')
CORE = open(os.path.join(D, 'tx_isp_t23_core.c')).read()


def fn(s, name):
    m = re.search(r'^static [^\n;]*\b%s\([^;{]*\)\n\{' % name, s, re.M)
    return s[m.start():s.index('\n}\n', m.start()) + 3]


H = r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define __user
#define __iomem
#define PAGE_SIZE 4096u
#define EINVAL 22
#define EBUSY 16
#define BIT(n) (1u << (n))
#define KERN_WARNING
#define KERN_NOTICE
#define KERN_INFO
#define ACCESS_ONCE(x) (x)
#define T23_IVDC_IOC_SET_DIRECT		0xc0045440U
#define T23_IVDC_IOC_SET_PADDR		0xc0045441U
static int bad, warned;
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
#define printk(f, ...) (warned += strstr(f, "refused") != NULL)
typedef int spinlock_t;
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 1)
#define spin_unlock_irqrestore(l, f) ((void)(f))
static uint32_t regtrace_framechan_stream_mask;
static bool regtrace_t23_vic_streaming;
static int t23_ivdc_direct_mode, t23_frame_path, copy_bad;
static int copy_from_user(void *d, const void *s, unsigned long n) { if (copy_bad) return n; memcpy(d, s, n); return 0; }
static int tx_isp_qbuf_phys_check(uint32_t p, uint32_t n) { return p < 0x2a00000 || p + n > 0x4000000 ? -EINVAL : 0; }
@t23_ivdc_misc_check@
static uint32_t regs[64], t23_isr_enable; static int hang, regtrace_t23_ivdc_state; static spinlock_t t23_top1c_lock;
static void *regtrace_t23_ivdc_base(void) { return regs; }
static void system_reg_write(uint32_t r, uint32_t v) { (void)r; (void)v; }
static uint32_t system_reg_read(uint32_t r) { (void)r; return 0; }
static uint32_t readl(void *p) { return *(uint32_t *)p; }
static void writel(uint32_t v, void *p) { *(uint32_t *)p = v; if (!hang && (uint32_t *)p == regs + 0x70 / 4) regs[0] = 0; }
static void udelay(int n) { (void)n; }
#define base_t char
@regtrace_t23_ivdc_core_init@
#define REGTRACE_FRAMECHAN_QBUF_SLOTS 4
#define T23_IVDC_Y_ADDR 1
#define T23_IVDC_UV_ADDR 2
struct tx_isp_nv12_buffer { uint32_t y_dma, uv_dma; };
static spinlock_t regtrace_framechan_done_lock; static uint32_t regtrace_t23_msca_parked = 1;
static bool regtrace_framechan_qbuf_deferred[3][4], regtrace_framechan_qbuf_queued[3][4];
static uint32_t regtrace_framechan_qbuf_userptr[3][4], regtrace_framechan_qbuf_len[3][4];
static bool regtrace_t23_ivdc_ch(int c) { (void)c; return false; }
static int regtrace_t23_build_msca_qbuf(int c, uint32_t p, uint32_t l, struct tx_isp_nv12_buffer *b)
{ (void)c; (void)l; b->y_dma = p; b->uv_dma = p; return p == 7; }
static int regtrace_t23_msca_fifo_push(int c, uint32_t y, uint32_t u) { (void)c; (void)u; return y == 9; }
@regtrace_framechan_unpark@
int main(void)
{
	uint32_t v = 1;
#define C(cmd) t23_ivdc_misc_check(cmd, (unsigned long)&v)
	OK(C(0xc004543fU) == 0);
	OK(C(T23_IVDC_IOC_SET_DIRECT) == 0);
	regtrace_framechan_stream_mask = 2; OK(C(T23_IVDC_IOC_SET_DIRECT) == -EBUSY);
	t23_ivdc_direct_mode = 1; OK(C(T23_IVDC_IOC_SET_DIRECT) == 0); t23_ivdc_direct_mode = 0;
	regtrace_framechan_stream_mask = 0; regtrace_t23_vic_streaming = true; OK(C(T23_IVDC_IOC_SET_DIRECT) == -EBUSY);
	regtrace_t23_vic_streaming = false; t23_frame_path = 1; OK(C(T23_IVDC_IOC_SET_DIRECT) == -EINVAL);
	copy_bad = 1; OK(C(T23_IVDC_IOC_SET_DIRECT) == 0); copy_bad = 0;
	v = 0x2b00000; OK(C(T23_IVDC_IOC_SET_PADDR) == 0);
	v = 0x100000; OK(C(T23_IVDC_IOC_SET_PADDR) == -EINVAL);
	v = 0; OK(C(T23_IVDC_IOC_SET_PADDR) == 0);
	hang = 1; regtrace_t23_ivdc_core_init(); OK(regtrace_t23_ivdc_state != 3);
	hang = 0; regtrace_t23_ivdc_core_init(); OK(regtrace_t23_ivdc_state == 3);
	for (v = 0; v < 4; v++) {
		regtrace_framechan_qbuf_deferred[0][v] = regtrace_framechan_qbuf_queued[0][v] = true;
		regtrace_framechan_qbuf_userptr[0][v] = v == 1 ? 9 : v == 2 ? 7 : 100 + v;
	}
	OK(regtrace_framechan_unpark(0) == 2 && warned == 1 && !regtrace_t23_msca_parked);
	return bad;
}
'''
TEXT = [('snapraw against the bypass graph', r'if \(t23_bp_graph\)\n\s+ret = -EBUSY;\n\s+else if \(!regtrace_t23_vic_streaming\)\n\s+ret = -EAGAIN;'),
        ('snapraw holds the stream lock', r'mutex_lock\(&regtrace_framechan_stream_lock\);\n\s+if \(t23_bp_graph\)\n\s+ret = -EBUSY;'),
        ('snapraw waits after a timeout', r'if \(!completed\)\n\s+msleep\(100\);'),
        ('snapraw region outside kernel memory', r'pfn_valid\(PFN_DOWN\(phys\)\) \|\| pfn_valid\(PFN_DOWN\(phys \+ size - 1\)\)'),
        ('bypass start failure keeps a running input', r'if \(!input_ran\)\n\s+regtrace_t23_source_input_stream\(0, "bypass-streamon-failed"\);'),
        ('parked masks under the done lock', r'spin_lock\(&regtrace_framechan_done_lock\);[^\n]*\n\s+regtrace_t23_msca_parked &= ~bit;\n\s+regtrace_t23_scratch_pending &= ~bit;\n\s+spin_unlock\(&regtrace_framechan_done_lock\);'),
        ('spinlock size assert', r'_Static_assert\(sizeof\(spinlock_t\) == 0,'),
        ('misc-ivdc check used', r'ret = t23_ivdc_misc_check\(cmd, arg\);\n\s+if \(!ret\)\n\s+ret = t23_ivdc_misc_ioctl')]


def check(s):
    err = [n for n, r in TEXT if len(re.findall(r, s)) != 1]
    try:
        c = re.sub(r'@(\w+)@', lambda m: fn(s, m.group(1)), H)
    except (AttributeError, ValueError):
        return err + ['function missing']
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(c)
        r = subprocess.run(['gcc', '-w', '-O1', '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            return err + ['host build: ' + r.stderr[:800]]
        r = subprocess.run([t + '/t'], capture_output=True, text=True, timeout=60)
        return err + ([r.stdout or 'crash'] if r.returncode else [])


e = check(CORE)
if e:
    print('\n'.join('t23_lows2_2107: ' + x for x in e)); sys.exit(1)
if '--mutate' in sys.argv:
    M = [('if (regtrace_framechan_stream_mask || regtrace_t23_vic_streaming)\n        return -EBUSY;', 'if (regtrace_t23_vic_streaming)\n        return -EBUSY;'),
         ('return val && t23_frame_path ? -EINVAL : 0;', 'return 0;'),
         ('return val && tx_isp_qbuf_phys_check(val, PAGE_SIZE) ? -EINVAL : 0;', 'return 0;'),
         ('if (val == (unsigned int)t23_ivdc_direct_mode)\n        return 0;', ''),
         ('               readl(base + 0x0));\n        return;\n', '               readl(base + 0x0));\n'),
         ('            lost++;\n', ''), ('if (t23_bp_graph)\n        ret = -EBUSY;', 'if (0)\n        ret = -EBUSY;'),
         ('if (!completed)\n        msleep(100);', 'if (!completed)\n        msleep(0);'),
         ('_Static_assert(sizeof(spinlock_t) == 0,', '_Static_assert(1,')]
    for a, b in M:
        assert a in CORE, a
        if not check(CORE.replace(a, b)):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_lows2_2107: %d mutants die' % len(M))
print('t23_lows2_2107: ok')
