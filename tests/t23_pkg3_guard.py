#!/usr/bin/env python3
"""t23_pkg3_guard.py 2106|2107|2091|2108 [--mutate] [driver/t23]

Host runs of functions taken out of tx_isp_t23_core.c (openimp #2106 probe unwind, #2107 bounds and
session state, #2091 idle clocks, #2108 dequeue
delay works), plus order checks in init / exit / last close.
--mutate: every listed change of the source has to fail.
"""
import os
import re
import subprocess
import sys
import tempfile

COMMON = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8; typedef uint32_t u32;
#define BUILD_BUG_ON(c) ((void)sizeof(char[1 - 2 * !!(c)]))
#define BIT(n) (1U << (n))
#define printk(...) ((void)0)
#define KERN_INFO
#define KERN_ERR
#define KERN_WARNING
#define EBUSY 16
#define ENODEV 19
#define ENOMEM 12
#define EINVAL 22
#define GFP_KERNEL 0
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095)
static int bad;
static char tr[4096];
#define T(...) snprintf(tr + strlen(tr), sizeof(tr) - strlen(tr), __VA_ARGS__)
#define OK(c) do { if (!(c)) { printf("line %d: %s [%s]\n", __LINE__, #c, tr); bad = 1; } } while (0)
'''

H2106 = r'''
/* 32-bit device layout on a 64-bit host: words hold small tokens */
#define REGTRACE_TX_ISP_MODULE_IRQDEV_OFFSET 0x80
struct platform_device { int x; };
static int irq_ok, map_ok, phy_ok;
static bool unmapped_first;
static void regtrace_t23_release_subdev_safe(struct platform_device *p, unsigned char *sd, bool irq, bool mem, bool *en)
{ (void)p; (void)en; OK(sd); T("release irq%d mem%d;", irq, mem); }
@regtrace_t23_probe_unwind@
static int run(int i, int m)
{
	static struct platform_device pd;
	unsigned char *sd = calloc(1, 512);

	tr[0] = 0;
	*(uint32_t *)(sd + 0x80) = i;
	*(uint32_t *)(sd + 184) = m;
	regtrace_t23_probe_unwind(&pd, sd);
	free(sd);
	return 0;
}
static bool t23_frame_path;
static uintptr_t t23_vfp_fs_sd;
static unsigned char dev[8], *regtrace_t23_vin_sd, *regtrace_t23_csi_sd, *regtrace_t23_vic_sd, *regtrace_t23_core_sd, *regtrace_t23_ivdc_sd, *regtrace_t23_fs_sd;
@regtrace_t23_children_bound@
int main(void)
{
	unsigned char **sd[] = { &regtrace_t23_vin_sd, &regtrace_t23_csi_sd, &regtrace_t23_vic_sd, &regtrace_t23_core_sd, &regtrace_t23_ivdc_sd, &regtrace_t23_fs_sd };
	unsigned int i;

	run(0, 0); OK(!strcmp(tr, "release irq0 mem0;"));
	run(38, 0); OK(!strcmp(tr, "release irq1 mem0;"));
	run(38, 1); OK(!strcmp(tr, "release irq1 mem1;"));
	run(0, 1); OK(!strcmp(tr, "release irq0 mem1;"));
	for (i = 0; i < 6; i++) *sd[i] = dev;
	OK(regtrace_t23_children_bound() == 0);
	for (i = 0; i < 6; i++) { *sd[i] = NULL; OK(regtrace_t23_children_bound() == -ENODEV); *sd[i] = dev; }
	t23_frame_path = true;
	OK(regtrace_t23_children_bound() == -ENODEV);
	t23_vfp_fs_sd = 1; regtrace_t23_fs_sd = NULL;
	OK(regtrace_t23_children_bound() == 0);
	return bad;
}
'''

H2107 = r'''
#define REGTRACE_FRAMECHAN_COUNT 4
#define REGTRACE_FRAMECHAN_QBUF_SLOTS 8
typedef int spinlock_t;
static int regtrace_framechan_done_lock;
#define spin_lock_irqsave(l, f) ((f) = 0, (*(l))++)
#define spin_unlock_irqrestore(l, f) ((void)(f), (*(l))--)
#define udelay(n) (delays += (n))
static unsigned delays, reads;
static bool regtrace_framechan_qbuf_queued[4][8];
static uint32_t regtrace_framechan_qbuf_len[4][8];
@regtrace_framechan_queued_too_small@
static uint32_t regtrace_t23_hvflip_request, regtrace_t23_isp_flip_mode;
static int regtrace_t23_sensor_flip_mode;
static bool regtrace_t23_hvflip_sensor_v, regtrace_t23_sensor_session_reinit;
@regtrace_t23_flip_session_open@
static uint32_t r28, last_w800;
static int32_t system_reg_read(uint32_t a) { if (++reads > 100000) { printf("endless poll\n"); exit(1); } return a == 0x28 ? r28 : 0; }
static int32_t system_reg_write(uint32_t a, uint32_t v) { if (a == 2048) last_w800 = v; return 0; }
@exception_handle@
@regtrace_t23_csi_rate_sel@
int main(void)
{
	/* stock csi_core_ops_init 0x5438..0x54ec: first value past each step, result */
	static const uint32_t rate[][2] = { { 80, 11 }, { 110, 0 }, { 150, 1 }, { 200, 2 }, { 250, 3 }, { 300, 4 }, { 400, 5 }, { 500, 6 }, { 600, 7 }, { 700, 8 }, { 800, 9 }, { 1000, 10 }, { 3000, 11 } };
	uint32_t c, k = 0;

	for (c = 0; c < 3000; c++) {
		while (c >= rate[k][0]) k++;
		OK(regtrace_t23_csi_rate_sel(c) == rate[k][1]);
		if (bad) return 1;
	}
	regtrace_framechan_qbuf_queued[1][3] = true; regtrace_framechan_qbuf_len[1][3] = 353280;
	regtrace_framechan_qbuf_len[1][4] = 10;
	OK(!regtrace_framechan_queued_too_small(1, 353280));
	OK(regtrace_framechan_queued_too_small(1, 353281));
	OK(!regtrace_framechan_queued_too_small(0, 3110400));
	OK(!regtrace_framechan_done_lock);
	regtrace_t23_hvflip_request = 2; regtrace_t23_isp_flip_mode = 1; regtrace_t23_sensor_flip_mode = 2; regtrace_t23_hvflip_sensor_v = true;
	regtrace_t23_flip_session_open();
	OK(!regtrace_t23_hvflip_request && !regtrace_t23_isp_flip_mode);
	OK(regtrace_t23_sensor_flip_mode == 2 && regtrace_t23_hvflip_sensor_v);
	regtrace_t23_sensor_session_reinit = true;
	regtrace_t23_flip_session_open();
	OK(regtrace_t23_sensor_flip_mode == -1 && !regtrace_t23_hvflip_sensor_v);
	r28 = 1; exception_handle(); OK(!delays && last_w800 == 1);
	r28 = 0; last_w800 = 0; exception_handle(); OK(delays <= 1000 && last_w800 == 1);
	return bad;
}
'''

H2108 = r'''
#define TASK_UNINTERRUPTIBLE 2
#define HRTIMER_MODE_REL 1
#define TX_ISP_FRAME_EVENT_BUFFER_DONE 0x3000006
typedef int64_t ktime_t;
static ktime_t ktime_set(long s, unsigned long ns) { return s * 1000000000LL + ns; }
struct t23_isp_channel { uint8_t r0[0x78]; uint32_t pad; uint8_t r1[0xc4 - 0x7c]; };
struct t23_isp_core { uint8_t r0[0xd4]; uint32_t self; uint8_t r1[0x154 - 0xd8]; uint32_t channels; uint8_t r2[64]; };
static struct t23_isp_core core;
static struct t23_isp_channel chans[3];
static uint32_t ispcore_sd;
static int isp_ch0_pre_dequeue_time, isp_ch1_dequeue_delay_time, state;
static unsigned char ch1_buf[28] = { 7 };
static ktime_t slept;
static int32_t rec[7];
static uintptr_t to;
static void private_set_current_state(int s) { state = s; }
static int private_schedule_hrtimeout(ktime_t *t, int m) { slept = m == 1 && state == 2 ? *t : -1; return 0; }
#define schedule_hrtimeout private_schedule_hrtimeout
static int tx_isp_send_event_to_remote(void *p, uint32_t ev, void *a) { to = (uintptr_t)p; if (ev == 0x3000006) memcpy(rec, a, sizeof(rec)); return 5; }
@isp_pre_frame_dequeue@
@isp_ch1_frame_dequeue_delay@
int main(void)
{
	static const int32_t want[7] = { 0, 0, 0, 0, 0, 1, 0x4380000 };

	ispcore_sd = core.self = (uint32_t)(uintptr_t)&core;
	core.channels = (uint32_t)(uintptr_t)chans;
	chans[0].pad = 0x100; chans[1].pad = 0x200;
	*(uint16_t *)((char *)&core + 296) = 1080;
	memset(rec, 0xee, sizeof(rec));
	isp_ch0_pre_dequeue_time = 8; isp_pre_frame_dequeue();
	OK(slept == 8000000 && to == 0x100 && !memcmp(rec, want, sizeof(rec)));
	isp_ch0_pre_dequeue_time = 2005; isp_pre_frame_dequeue(); OK(slept == 2005000000LL);
	isp_ch1_dequeue_delay_time = 12; isp_ch1_frame_dequeue_delay();
	OK(slept == 12000000 && to == 0x200 && !memcmp(rec, ch1_buf, sizeof(rec)));
	return bad;
}
'''

H2091 = r'''
#define REGTRACE_TX_ISP_MODULE_CLK_PTR_OFFSET 0xbc
#define REGTRACE_TX_ISP_MODULE_CLK_NUM_OFFSET 0xc0
struct clk;
static void private_clk_disable(struct clk *c) { T("%u;", (unsigned)(uintptr_t)c); }
static bool t23_idle_clk_gate = true;
static unsigned char dev[4][0x100], *regtrace_t23_core_sd = dev[0], *regtrace_t23_csi_sd = dev[1], *regtrace_t23_vic_sd = dev[2], *regtrace_t23_ivdc_sd = dev[3];
static bool regtrace_t23_core_clks_enabled, regtrace_t23_csi_clks_enabled, regtrace_t23_vic_clks_enabled, regtrace_t23_ivdc_clks_enabled;
@regtrace_t23_disable_subdev_clks@
@regtrace_t23_disable_stream_clks@
int main(void)
{
	static uint32_t tab[4][3] __attribute__((aligned(16)));	/* linked below 4 GB (-no-pie) */
	int i, j;

	for (i = 0; i < 4; i++) {
		for (j = 0; j < 3; j++) tab[i][j] = 10 * (i + 1) + j;
		*(uint32_t *)(dev[i] + 0xbc) = (uint32_t)(uintptr_t)tab[i];
		*(uint32_t *)(dev[i] + 0xc0) = i == 0 ? 3 : 1;
	}
	tab[0][1] = 0;
	regtrace_t23_disable_stream_clks(); OK(!tr[0]);
	regtrace_t23_core_clks_enabled = regtrace_t23_csi_clks_enabled = regtrace_t23_vic_clks_enabled = regtrace_t23_ivdc_clks_enabled = true;
	t23_idle_clk_gate = false; regtrace_t23_disable_stream_clks(); OK(!tr[0] && regtrace_t23_core_clks_enabled);
	t23_idle_clk_gate = true; regtrace_t23_disable_stream_clks();
	OK(!strcmp(tr, "40;30;20;12;10;"));
	OK(!regtrace_t23_core_clks_enabled && !regtrace_t23_csi_clks_enabled && !regtrace_t23_vic_clks_enabled && !regtrace_t23_ivdc_clks_enabled);
	tr[0] = 0; regtrace_t23_disable_stream_clks(); OK(!tr[0]);
	return bad;
}
'''


def func(src, name):
    m = re.search(r'^(static )?[a-z_0-9]+ (__init )?(\*)?%s\([^;{]*\)\s*\{.*?^\}\n' % name, src, re.M | re.S)
    if not m:
        raise SystemExit('t23_pkg3_guard: %s not found' % name)
    return m.group(0)


def order(body, *names):
    at = -1
    for n in names:
        i = body.find(n, at + 1)
        if i < 0:
            return 'order: "%s" missing after the previous one' % n
        at = i
    return None


def check_2106(src):
    for v in ('csi', 'vic', 'core'):
        b = func(src, 'regtrace_t23_probe_%s_safe' % v)
        if b.count('goto fail;') != 1 or 'goto fail_sd;' not in b:
            return '%s probe: a failure after the subdev init skips the unwind' % v
        e = order(b, 'goto fail;', 'goto fail_sd;', 'fail_sd:', 'regtrace_t23_probe_unwind(pdev,', 'fail:', 'private_kfree(%s)' % v)
        if e:
            return '%s probe: %s' % (v, e)
    if 'already exists' in ''.join(func(src, f) for f in ('regtrace_register_tx_isp_miscdev', 'regtrace_register_framechans')) or 'EEXIST) {' in src:
        return 'a taken misc node counts as success'
    b = func(src, 'tx_isp_fs_probe')
    e = order(b, 'FC32(fs, 0xdc) == 0', 'goto free_sd;', 'while (--i >= 0)', 'FC32(chan, 0x2d0) != 0', 'free_sd:', 'regtrace_t23_probe_unwind(')
    if e:
        return 'fs probe ' + e
    e = order(func(src, 'init_module'), 'regtrace_register_real_platforms()', 'regtrace_t23_children_bound()', 'regtrace_register_tx_isp_miscdev()')
    if e:
        return 'init ' + e
    e = order(func(src, 'cleanup_module'), 'regtrace_t23_vin_proc_exit();', 'regtrace_unregister_real_platforms();')
    return 'exit ' + e if e else None


def check_2107(src):
    b = func(src, 'ispcore_interrupt_service_routine')
    if len(re.findall(r'n = T23_ISR_FIFO_MAX; n && !\(FC32\(r, 0xd[123]3c\) & 1\); r = ISR_REGS\(sd\), n--\)', b)) != 3:
        return 'core ISR: a done FIFO drain has no bound'
    e = order(func(src, 'regtrace_t23_program_msca_format'), 'sizeimage = layout.sizeimage', 'regtrace_framechan_queued_too_small(channel, format->pix.sizeimage)', 'return -EBUSY;', 'tisp_channel_main_attr_set(')
    if e:
        return 'SET_FMT ' + e
    if 'regtrace_t23_flip_session_open();' not in func(src, 'regtrace_tx_isp_open'):
        return 'the first open keeps the flip of the last session'
    if '(system_reg_read(0xe00cU) >> 1);' not in func(src, 'tisp_msca_ch_curve_write_ctrl'):
        return 'curve busy mask'
    for p in ('msca_scratch, regtrace_t23_msca_scratch', 'msca_fifo_rearm, regtrace_t23_msca_fifo_rearm'):
        if 'module_param_named(%s, bool, 0444);' % p not in src:
            return p + ' is writable while streaming'
    return None


def check_2091(src):
    b = func(src, 'regtrace_t23_txisp_last_close')
    e = order(b, 'regtrace_t23_txisp_stream_locked(0', 'mutex_unlock(&regtrace_framechan_stream_lock);', 'cancel_work_sync(&regtrace_t23_source_ae_hlil_work_item);',
              'mutex_lock(&regtrace_framechan_stream_lock);', '!regtrace_framechan_stream_mask && !regtrace_t23_txisp_streaming && !t23_bp_streaming &&',
              '!regtrace_t23_vic_streaming && !regtrace_t23_core_started', 't23_aelift_sync();', 't23_adrlift_sync();', 'regtrace_t23_disable_stream_clks();')
    if e:
        return 'last close ' + e
    for p in ('clka_name', 'clk_name'):
        if 'static char * %s = "mpll";' % p not in src:
            return p + ' default is not mpll'
    return None


def check_2108(src):
    return None


MUT = {
    '2108': [('(isp_ch0_pre_dequeue_time % 1000) * 1000000', '0'), ('isp_ch0_pre_dequeue_time / 1000,', '0,'), ('{ 0, 0, 0, 0, 0, 1, 0 };', '{ 0, 0, 0, 0, 0, 0, 0 };'),
             ('*(uint16_t *)((char *)self + 296) << 16', '*(uint16_t *)((char *)self + 296)'), ('(isp_ch1_dequeue_delay_time % 1000) * 1000000', '0')],
    '2106': [('= *(uint32_t *)(sd + 184) != 0;', '= true;'), ('IRQDEV_OFFSET) != 0;', 'IRQDEV_OFFSET) == 0;'),
             ('    regtrace_t23_probe_unwind(pdev, csi);\n', ''), ('    regtrace_t23_probe_unwind(pdev, (unsigned char *)vic);\n', ''),
             ('    regtrace_t23_probe_unwind(pdev, (unsigned char *)core);\n', ''), ('while (--i >= 0) {', 'while (--i > 0) {'),
             ('	regtrace_t23_probe_unwind(pdev, (unsigned char *)fs);\n', ''), ('		if (FC32(chan, 0x2d0) != 0)\n', ''),
             ('        ret = regtrace_t23_children_bound();\n', '        ret = 0;\n'), ('!regtrace_t23_ivdc_sd ? "ivdc" : NULL', 'NULL'),
             ('(t23_frame_path ? (uintptr_t)t23_vfp_fs_sd : (uintptr_t)regtrace_t23_fs_sd)', 'regtrace_t23_fs_sd'),
             ('    regtrace_t23_vin_proc_exit();\n    regtrace_unregister_real_platforms();\n', '    regtrace_unregister_real_platforms();\n    regtrace_t23_vin_proc_exit();\n')],
    '2107': [('    if (clk < 80U)\n        return 11;', '    if (clk < 80U)\n        return 0;'), ('regtrace_framechan_qbuf_len[channel][i] < sizeimage)', 'regtrace_framechan_qbuf_len[channel][i] <= sizeimage)'),
             ('        if (regtrace_framechan_qbuf_queued[channel][i] &&\n            regtrace_framechan_qbuf_len', '        if (true &&\n            regtrace_framechan_qbuf_len'),
             ('    if (regtrace_framechan_queued_too_small(channel, format->pix.sizeimage))\n        return -EBUSY;\n', ''),
             ('tries < 1000 && !(system_reg_read(0x28) & 1)', '!(system_reg_read(0x28) & 1)'), ('tries < 1000 && !(system', 'tries < 1000 && (system'),
             ('n && !(FC32(r, 0xd23c) & 1)', '!(FC32(r, 0xd23c) & 1)'), ('        regtrace_t23_flip_session_open();\n', ''),
             ('    regtrace_t23_hvflip_request = 0;\n    regtrace_t23_isp_flip_mode = 0;\n', '    regtrace_t23_isp_flip_mode = 0;\n'),
             ('    regtrace_t23_hvflip_request = 0;\n    regtrace_t23_isp_flip_mode = 0;\n', '    regtrace_t23_hvflip_request = 0;\n'),
             ('        regtrace_t23_sensor_flip_mode = -1;\n', ''), ('(system_reg_read(0xe00cU) >> 1);', '((system_reg_read(0xe00cU) >> 1) & 1U);'),
             ('module_param_named(msca_scratch, regtrace_t23_msca_scratch, bool, 0444);', 'module_param_named(msca_scratch, regtrace_t23_msca_scratch, bool, 0644);')],
    '2091': [('    while (n--) {\n        struct clk *clk = (struct clk *)(uintptr_t)clks[n];', '    while (--n) {\n        struct clk *clk = (struct clk *)(uintptr_t)clks[n];'),
             ('    if (!sd || !*enabled)\n        return;\n    clks', '    if (!sd)\n        return;\n    clks'),
             ('        if (clk && !IS_ERR(clk))\n            private_clk_disable(clk);\n    }\n}', '        private_clk_disable(clk);\n    }\n}'),
             ('    *enabled = false;\n    while (n--)', '    while (n--)'), ('    if (!t23_idle_clk_gate)\n        return;\n    regtrace_t23_disable', '    regtrace_t23_disable'),
             ('    regtrace_t23_disable_subdev_clks(regtrace_t23_vic_sd, &regtrace_t23_vic_clks_enabled);\n', ''),
             ('        !regtrace_t23_vic_streaming && !regtrace_t23_core_started) {', '        !regtrace_t23_vic_streaming) {'),
             ('        t23_aelift_sync();\n        t23_adrlift_sync();\n        regtrace_t23_disable', '        regtrace_t23_disable'),
             ('static char * clka_name = "mpll";', 'static char * clka_name;'), ('static char * clk_name = "mpll";', 'static char * clk_name;')],
}
HOST = {'2108': H2108, '2106': H2106, '2107': H2107, '2091': H2091}
SRC = {'2108': check_2108, '2106': check_2106, '2107': check_2107, '2091': check_2091}


def run(which, src, tmp):
    e = SRC[which](src)
    if e:
        return e
    c = COMMON + re.sub(r'^@(\w+)@$', lambda m: func(src, m.group(1)), HOST[which], flags=re.M)
    p = os.path.join(tmp, 'm.c')
    with open(p, 'w') as f:
        f.write(c)
    r = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-w', '-no-pie', '-o', p[:-2], p], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('t23_pkg3_guard: compile failed\n' + r.stderr[:1500])
    r = subprocess.run([p[:-2]], capture_output=True, text=True, timeout=60)
    return None if r.returncode == 0 else (r.stdout or 'rc %d' % r.returncode)


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    which = a[0]
    d = a[1] if len(a) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 't23')
    src = open(os.path.join(d, 'tx_isp_t23_core.c')).read()
    with tempfile.TemporaryDirectory() as tmp:
        e = run(which, src, tmp)
        if e:
            print('t23_pkg3_guard %s: FAIL %s' % (which, e.strip()))
            return 1
        if '--mutate' in sys.argv:
            for i, (x, y) in enumerate(MUT[which]):
                if src.count(x) < 1:
                    print('t23_pkg3_guard %s: mutant %d does not apply: %s' % (which, i, x[:80]))
                    return 1
                if not run(which, src.replace(x, y), tmp):
                    print('t23_pkg3_guard %s: mutant %d survived: %s' % (which, i, x[:80]))
                    return 1
            print('t23_pkg3_guard %s: %d mutants killed' % (which, len(MUT[which])))
    print('t23_pkg3_guard %s: ok' % which)
    return 0


sys.exit(main())
