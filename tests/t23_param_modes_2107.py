#!/usr/bin/env python3
"""openimp #2107 (A3-13): every T23 module parameter that is writable at run time was reviewed; what a write while streaming
or between two sessions can break is read only (load time).  usage: t23_param_modes_2107.py [--mutate]"""
import glob, os, re, subprocess, sys, tempfile
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
FILES = sorted(glob.glob(D + '/t23/*.[ch]') + glob.glob(D + '/t23/*.inc') + [D + '/common/tx_isp_dn_vis_mod.h'])
SRC = {os.path.basename(f): open(f, errors='replace').read() for f in FILES}
CORE, AERT = 'tx_isp_t23_core.c', 'tx_isp_t23_ae_runtime.inc'

# writable, reviewed 2026-12-29: read once per use, range checked or used at the next start only
WRITABLE = set('''
awb_ev_blend awb_sat_weight awb_gw_fallback source_awb_lum_th source_awb_stock_th source_awb_hlil source_awb_hlil_interval
ae_oem_debug tgain_keep ae_session_keep ae_speed ae_speed_dn ae_speed_dnk ae_speed_min ae_speed_boost ae_speed_hist
ae_flicker_detect antiflicker_auto ae_flicker_thr ae_flicker_tol ae_flicker_n ae_flicker_hist antiflicker_auto_hold
source_ae_force_packed source_total_gain_q16 source_ae_hlil source_ae_hlil_interval source_ae_hlil_target
dn_vis dn_vis_min_g dn_vis_sat_g dn_vis_ir_rg dn_vis_ir_bg gamma_ev_knot gamma_ev_str gamma_ev_fixed
mdns_ref_hold source_park_uninitialized_mdns source_sdns_internal_enable source_sdns_wdr source_adr_internal_enable
source_adr_dynamic source_defog_internal_enable source_gib_ir_value source_lsc_ct source_lsc_initial_flip
source_lsc_initial_mirror source_bcsh_trace source_core_bayer source_sensor_fps sensor_session_reinit idle_clk_gate
t23_isr_enable isp_osd algo_get_wait fcrop_upscale_pct qbuf_cache_inv qbuf_guard msca_flip_skip_noop msca_keep_enabled
msca_restart_skip chan_stop_keep_input msca_session_release t23_runtime_trace crumbs'''.split())
# read only on purpose, with the harm of a write at run time
LOCKED = {
    'source_core_tuning_path': 'the kernel frees the old string while a profile load reads it',
    'isp_block_reset': 'the next start keeps addresses of the last session in the output FIFOs',
    'chan_stop_drain': 'buffers are released while the hardware still writes them',
    'crumb_addr': 'physical address the driver writes to',
    'msca_rel_origin': 'one channel window relative, the others absolute: window outside the input',
    'source_ae_stats_init': 'AE statistics without a buffer address at the next start',
    'source_ccm_tuning_init': 'matrix updates without loaded tables',
    'source_sharpen_tuning_init': 'sharpening on without loaded tables',
    'msca_scratch': 'parked outputs', 'msca_fifo_rearm': 'hang with a stopped input'}


def params(src):
    out = {}
    for s in src.values():
        for m in re.finditer(r'^[ \t]*module_param(?:_\w+)?\(([^;]*?)\);', s, re.M):
            a = [x.strip() for x in m.group(1).split(',')]
            if a[0] != 'name':              # body of the t23_bringup_param macros
                out[a[0]] = a[-1]
    return out


def fn(s, name):
    m = re.search(r'^static [^\n;]*\b%s\([^;{]*\)\n\{' % name, s, re.M)
    return s[m.start():s.index('\n}\n', m.start()) + 3]


H = r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define ACCESS_ONCE(x) (x)
#define KERN_WARNING
#define printk(...) ((void)0)
#define printk_ratelimited(...) ((void)0)
#define min(a, b) ((a) < (b) ? (a) : (b))
typedef unsigned int uint;
static uint regtrace_t23_chan_stop_drain = 0xffffffffU, naps, regtrace_t23_chan_drain_waits, regtrace_t23_chan_drain_ticks_max,
	regtrace_t23_chan_drain_timeouts, regtrace_t23_scratch_settle_ticks_max, regtrace_t23_scratch_settle_timeouts;
static uint32_t regtrace_t23_scratch_pending = 1, regtrace_t23_msca_ch_en = 7;
static bool regtrace_t23_vic_streaming = true, regtrace_framechan_streaming[3] = { true, true, true };
static uint regtrace_framechan_hw_queued(int c) { (void)c; return 2; }
static void private_msleep(int ms) { (void)ms; if (++naps > 1000) { printf("waits for ever\n"); _Exit(1); } }
@DEF@
@regtrace_t23_scratch_settle@
@regtrace_framechan_drain_wait@
int main(void)
{
	regtrace_framechan_drain_wait(0); if (naps > 100) return 1;
	naps = 0; regtrace_t23_scratch_settle("t"); if (naps > 100) return 1;
	naps = 0; regtrace_t23_chan_stop_drain = 21; regtrace_framechan_drain_wait(0); regtrace_t23_scratch_settle("t");
	return naps != 42;
}
'''.replace('#include <stdbool.h>', '#include <stdbool.h>\n#include <stdlib.h>')


def check(src):
    p = params(src)
    w = {n for n, m in p.items() if m not in ('0444', 'S_IRUGO', '0')}
    err = ['%s is writable at run time: %s' % (n, LOCKED[n]) for n in sorted(w & set(LOCKED))]
    err += ['%s is writable at run time and not reviewed' % n for n in sorted(w - WRITABLE - set(LOCKED))]
    err += ['parameter %s is gone' % n for n in sorted((WRITABLE | set(LOCKED)) - set(p))]
    for f, a in ((CORE, 'ACCESS_ONCE(regtrace_t23_source_awb_hlil_interval)'), (AERT, 'ACCESS_ONCE(regtrace_t23_source_ae_hlil_interval)')):
        if a not in src[f]:
            err.append('interrupt path: divisor can change between the test and the division: ' + a)
    s = src[CORE]
    try:
        c = H.replace('@DEF@', re.search(r'^#define T23_CHAN_STOP_DRAIN_MAX .*$', s, re.M).group(0) if 'T23_CHAN_STOP_DRAIN_MAX' in s else '')
        c = re.sub(r'@(\w+)@', lambda m: fn(s, m.group(1)), c)
    except (AttributeError, ValueError):
        return err + ['function missing']
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(c)
        r = subprocess.run(['gcc', '-w', '-O1', '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            return err + ['host build: ' + r.stderr[:800]]
        r = subprocess.run([t + '/t'], capture_output=True, text=True, timeout=60)
        return err + (['drain wait: ' + r.stdout.strip()] if r.returncode else [])


e = check(SRC)
if e:
    print('\n'.join('t23_param_modes_2107: ' + x for x in e)); sys.exit(1)
if '--mutate' in sys.argv:
    M = [(CORE, r'(module_param_named\(%s,[^;]*?)0444\);' % n, r'\g<1>0644);') for n in LOCKED]
    M += [(CORE, r'(crumb_phys,[^;]*?)0444\);', r'\g<1>0644);'),
          (CORE, r'ACCESS_ONCE\(regtrace_t23_source_awb_hlil_interval\)', 'regtrace_t23_source_awb_hlil_interval'),
          (AERT, r'ACCESS_ONCE\(regtrace_t23_source_ae_hlil_interval\)', 'regtrace_t23_source_ae_hlil_interval'),
          (CORE, r'left && i < min\(regtrace_t23_chan_stop_drain, T23_CHAN_STOP_DRAIN_MAX\)', 'left && i < regtrace_t23_chan_stop_drain'),
          (CORE, r'i < min\(regtrace_t23_chan_stop_drain, T23_CHAN_STOP_DRAIN_MAX\); i\+\+\)\n', 'i < regtrace_t23_chan_stop_drain; i++)\n')]
    for f, a, b in M:
        m = dict(SRC); m[f], k = re.subn(a, b, SRC[f], count=1); assert k == 1, a
        if not check(m):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_param_modes_2107: %d mutants die' % len(M))
print('t23_param_modes_2107: ok')
