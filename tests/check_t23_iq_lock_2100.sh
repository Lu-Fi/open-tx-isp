#!/bin/sh
# check_t23_iq_lock_2100.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2100)
# One lock for the EV / gain / CT driven block updates: AE work, AWB work, custom AE ioctl and tuning controls take
# t23_iq_mutex; a control gives it up while it waits for one of the works (else both wait for ever).  Host model: the
# real tx_isp_t23_iq_lock.h and the real bodies of the callers; the stubs check who holds the lock.
N=check_t23_iq_lock_2100
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}
[ -r "$D/tx_isp_t23_core.c" ] || { echo "$N: $D not readable"; exit 2; }
CC=${HOSTCC:-cc}; command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v re="$1" '$0 ~ re {p=1} p {print} p && /^}/ {exit}' "$2"; }
model() {	# model <dir>
	c=$1/tx_isp_t23_core.c
	[ -r "$1/tx_isp_t23_iq_lock.h" ] || { echo "no IQ update lock"; return 1; }
	# day/night refresh: gives the lock up around the wait for the AE work
	body '^static void regtrace_t23_source_dn_params_refresh[(]const char [*]reason[)]$' "$c" | tr -d '\n' |
		grep -Eq 't23_iq_drop\(\);[[:space:]]*flush_work\(&t23_aelift_work\);[[:space:]]*t23_iq_retake\(iq\);[[:space:]]*mutex_lock\(&t23_aelift_mutex\);' ||
		{ echo "day/night refresh waits for the AE work with the lock"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#define KERN_WARNING ""
#define KERN_INFO ""
#define printk(...) ((void)0)
#define ACCESS_ONCE(x) (x)
#define spin_lock_irqsave(l, f) ((f) = 0)
#define spin_unlock_irqrestore(l, f) ((void)(f))
struct task_struct { int x; }; static struct task_struct me, other; static struct task_struct *current = &me;
struct mutex { int held; }; struct work_struct { int x; }; struct completion { int x; };
#define DEFINE_MUTEX(n) struct mutex n
static void fail(const char *w) { printf("%s\n", w); exit(1); }
static void mutex_lock(struct mutex *m) { if (m->held) fail("deadlock: lock taken twice"); m->held = 1; }
static void mutex_unlock(struct mutex *m) { if (!m->held) fail("unlock without lock"); m->held = 0; }
static int tuning_calls, awb_runs, ev_calls, tg_calls;
EOF
	cat "$1/tx_isp_t23_iq_lock.h"
	cat <<'EOF'
static DEFINE_MUTEX(regtrace_t23_tuning_mutex); static DEFINE_MUTEX(t23_aelift_mutex);
static void need(const char *w) { if (!t23_iq_mutex.held) fail(w); }
static void regtrace_t23_text_check(const char *a, unsigned b) {}
static void regtrace_t23_source_awb_hlil_work_body(struct work_struct *w) { need("AWB work without the lock"); awb_runs++; }
static struct work_struct regtrace_t23_source_ae_hlil_work_item, regtrace_t23_source_awb_hlil_work_item;
static bool regtrace_t23_ae_hlil_paused, regtrace_t23_awb_hlil_paused; static int regtrace_t23_ae_hlil_lock, regtrace_t23_awb_hlil_lock;
static int cancel_work_sync(struct work_struct *w) { if (t23_iq_mutex.held) fail("deadlock: waits for a work with the lock"); return 0; }
static long pause_test(void);
static long regtrace_isp_m0_control_unlocked(unsigned a, unsigned long b) { need("control without the lock"); tuning_calls++; return pause_test(); }
struct t23_aelift_event { uint32_t id, args[4]; };
#define T23_AELIFT_EVENTS 8
static struct t23_aelift_event t23_aelift_ev[8]; static unsigned t23_aelift_ev_count; static int t23_aelift_ev_lock;
static bool t23_aelift_ready = true, t23_aelift_debug, t23_aelift_expo_dirty, t23_algo_ae_on; static uint32_t t23_aelift_it, t23_aelift_again, t23_aelift_tgain;
static int t23_ae_flicker_detect, t23_antiflicker_auto; static struct { int on; } t23_flk; static struct completion t23_algo_ae_comp;
static void t23_ae_speed_update(void) {} static void t23_flicker_ae_run(void) {} static void complete(struct completion *c) {}
#define T23_AELIFT_CALL(...) ((void)0)
#define unlikely(x) (x)
static void t23_aelift_fs_latch(uint32_t v) {}
static uint32_t tisp_math_exp2(uint32_t a, uint32_t b, uint32_t c) { return a; }
static void t23_aelift_ev_event(uint32_t a, uint32_t b) { need("EV update without the lock"); if (t23_aelift_mutex.held) fail("EV update inside the AE mutex"); ev_calls++; }
static int regtrace_t23_source_apply_total_gain_value(uint32_t a, uint32_t b, bool c, bool d) { need("gain update without the lock"); tg_calls++; return 0; }
static int regtrace_t23_sensor_allocate_exposure(uint32_t it, uint32_t l, uint32_t *p, uint32_t *a, uint32_t *gl, uint32_t *gq) { *p = 0; *a = it; *gl = 0; *gq = 0x10000; return 0; }
static uint32_t tisp_log2_fixed_to_fixed(uint32_t a, int b, int c) { return a; }
static uint32_t t23_algo_q10_mul(uint32_t a, uint32_t b) { return (uint32_t)((uint64_t)a * b >> 10); }
static uint32_t t23_algo_q10_div(uint32_t a, uint32_t b) { return (uint32_t)(((uint64_t)a << 10) / b); }
static int system_reg_write_ae(int a, uint32_t b, uint32_t c) { return 0; }
static void regtrace_t23_call_sensor_exposure(uint32_t a, const char *b) {}
static bool regtrace_t23_source_ae_oem = true; static uint8_t oem_tisp_ae_ctrls[256], tisp_ae_ctrls[256]; static uint32_t t23_algo_ae_ev, t23_algo_ae_tgain;
EOF
	for re in '^static void regtrace_t23_source_awb_hlil_work[(]struct work_struct [*]work[)]$'; do body "$re" "$1/tx_isp_t23_awb_runtime.inc"; done
	body '^static void t23_aelift_work_fn[(]struct work_struct [*]work[)]$' "$1/tx_isp_t23_ae_oem_glue.inc"
	body '^static void t23_algo_ae_apply[(]const uint32_t [*]in[)]$' "$c"
	body '^static void regtrace_t23_source_algo_pause[(]void[)]$' "$c"
	body '^static long regtrace_isp_m0_control[(]unsigned int cmd, unsigned long arg[)]$' "$c"
	cat <<'EOF'
static long pause_test(void) { regtrace_t23_source_algo_pause(); need("lock not taken again after the wait"); return 7; }
int main(void)
{
	uint32_t in[14] = { 0, 0, 1, 0, 100, 0x800, 0x400, 0x400 };
	regtrace_t23_source_awb_hlil_work(NULL);
	t23_aelift_ev_count = 2; t23_aelift_ev[0].id = 6; t23_aelift_ev[1].id = 4; t23_aelift_work_fn(NULL); t23_aelift_work_fn(NULL);
	t23_algo_ae_apply(in);
	if (regtrace_isp_m0_control(0, 0) != 7) fail("control result lost");
	/* a caller that does not hold it (lifted dispatcher, stream stop) must not release another one's lock */
	t23_iq_lock(); t23_iq_owner = &other;
	if (t23_iq_drop()) fail("released the lock of another task");
	t23_iq_retake(false); t23_iq_owner = &me; t23_iq_unlock();
	if (t23_iq_mutex.held || regtrace_t23_tuning_mutex.held || t23_aelift_mutex.held) fail("a lock stays held");
	if (awb_runs != 1 || ev_calls != 2 || tg_calls != 2 || tuning_calls != 1) fail("update lost");
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m" || return 1
	# the extended controls and SwitchBin (own lock pair, same order)
	body '^static long regtrace_isp_m0_ext_control[(]unsigned long arg[)]$' "$c" | tr -d '\n' | grep -Eq 't23_iq_lock\(\);[[:space:]]*ret = regtrace_isp_m0_ext_control_unlocked\(arg\);[[:space:]]*t23_iq_unlock\(\);' || { echo "extended controls without the lock"; return 1; }
	body '^static long t23x_switch_bin_prelock[(]uint32_t uptr[)]$' "$1/tx_isp_t23_tuning_ext.inc" | tr -d '\n' | grep -Eq 't23_iq_lock\(\);[[:space:]]*ret = regtrace_t23_switch_bin_commit\(day, night\);[[:space:]]*t23_iq_unlock\(\);' || { echo "SwitchBin without the lock"; return 1; }
}
out=$(model "$D"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (all block updates under one lock, no wait for a work with it)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r l f m; do
	n=$((n + 1)); rm -rf "$W/d"; mkdir "$W/d"
	for x in tx_isp_t23_core.c tx_isp_t23_iq_lock.h tx_isp_t23_awb_runtime.inc tx_isp_t23_ae_oem_glue.inc tx_isp_t23_tuning_ext.inc; do cp "$D/$x" "$W/d/"; done
	sed "$m" "$D/$f" > "$W/d/$f"
	cmp -s "$W/d/$f" "$D/$f" && { echo "$N: mutation $l does not apply"; exit 1; }
	o=$(model "$W/d"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $l killed ($(printf '%s\n' "$o" | head -1))"; else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
awb_unlocked|tx_isp_t23_awb_runtime.inc|/^    t23_iq_\(un\)\{0,1\}lock();/d
ae_unlocked|tx_isp_t23_ae_oem_glue.inc|/^static void t23_aelift_work_fn/,/^}/{/t23_iq_/d;}
custom_ae_unlocked|tx_isp_t23_core.c|/^static void t23_algo_ae_apply/,/^}/{/t23_iq_/d;}
control_unlocked|tx_isp_t23_core.c|/^static long regtrace_isp_m0_control(/,/^}/{/t23_iq_/d;}
ext_control_unlocked|tx_isp_t23_core.c|/^static long regtrace_isp_m0_ext_control(/,/^}/{/t23_iq_/d;}
pause_keeps_lock|tx_isp_t23_core.c|/^static void regtrace_t23_source_algo_pause/,/^}/s/= t23_iq_drop();/= false;/
pause_no_retake|tx_isp_t23_core.c|/^static void regtrace_t23_source_algo_pause/,/^}/s/t23_iq_retake(iq);//
refresh_keeps_lock|tx_isp_t23_core.c|/^static void regtrace_t23_source_dn_params_refresh/,/^}/s/= t23_iq_drop();/= false;/
drop_any_owner|tx_isp_t23_iq_lock.h|s/if (ACCESS_ONCE(t23_iq_owner) != current)/if (!t23_iq_mutex.held)/
switchbin_unlocked|tx_isp_t23_tuning_ext.inc|/^static long t23x_switch_bin_prelock/,/^}/{/t23_iq_/d;}
MUT
[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
