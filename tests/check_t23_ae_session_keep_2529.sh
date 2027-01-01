#!/bin/sh
# check_t23_ae_session_keep_2529.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2529, beyond vendor)
# A new /dev/tx-isp session goes on from the exposure of the last one.  Host model: the real bodies of
# t23_aelift_session_open, t23_aelift_session_keep and t23_aelift_start run against stubs; t23_aelift_init stands for
# stock tiziano_ae_init (tx-isp-t23.ko 0x487bc: _ae_result from the bin; IspAeFlag[0] untouched).
# --mutate: every source mutant must make the model fail.
N=check_t23_ae_session_keep_2529
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; G=$D/tx_isp_t23_ae_oem_glue.inc; C=$D/tx_isp_t23_core.c
[ -r "$G" ] && [ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && $0 !~ /;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }

guard() {	# another sensor must not get this sensor's exposure
	body "$1" 'static void regtrace_t23_drop_sensor_caches(void)' | grep -q 'memset(t23_aelift_last, 0, sizeof(t23_aelift_last));'
}

offguard() {	# the pause starts when the sensor stops (#2591)
	body "$1" 'static int regtrace_t23_call_sensor_stream(' | grep -A1 'if (!enable)' | grep -q '^            t23_aelift_stream_off();'
}

model() {	# model <glue.inc>
	cat > "$W/m.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define spin_lock_irqsave(l, f) ((f) = 0, (void)(l))
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#define printk(...) ((void)0)
#define KERN_WARNING ""
#define T23_AELIFT_STATE_BYTES 64
#define GFP_KERNEL 0
#define kmalloc(n, f) malloc(n)
#define T23_AELIFT_CALL(...) ((void)0)
#include "../common/tx_isp_ae_start.h"
#define T23_AES_WAIT 3U
#define T23_AES_SHORT 2U
#define HZ 100
static unsigned long jiffies = (unsigned long)-150;	/* wraps in the first pause */
static struct tx_isp_ae_start t23_ae_start;
static uint8_t oem__AePointPos[8] = { 10 }, oem_sensor_info[156];
static uint32_t t23_aelift_alloc_again(uint32_t gain, uint16_t *code, uint32_t a, uint32_t b) { (void)a; (void)b; *code = gain ? 99 : 7; return 0; }
struct regtrace_t23_ev_info { uint32_t line_us; };
static uint8_t oem__ae_result[24], oem_IspAeFlag[44], oem_total_gain_old[4], oem_again_old[4], oem_tisp_ae_ctrls[176];
static uint32_t regtrace_t23_source_sensor_width = 1280, regtrace_t23_source_sensor_height = 720, held_fps = 0x10019;
static void t23_algo_gates_open(void) { }	/* openimp #2708, check_gate_1462.sh */
#define T23_AE_WORDS(obj) ((uint32_t *)(void *)(obj))
static uint8_t oem_sensor_ctrl[180];
static uint32_t regtrace_t23_sensor_fps_request;	/* openimp #2739, t23_dn_it_limit_check.sh */
static bool regtrace_t23_source_ae_oem = true, regtrace_t23_sensor_session_reinit = true, t23_aelift_new_session, t23_aelift_ev_seen, t23_aelift_inited, t23_aelift_flicker_pend, t23_aelift_expo_dirty;
static uint32_t t23_aelift_last[2], t23_aelift_it, t23_aelift_again, t23_aelift_init_w, t23_aelift_init_h, t23_aelift_init_fps, t23_aelift_tgain, t23_aelift_max_set[4];
static unsigned t23_tgain_keep, t23_aelift_ev_count, regtrace_t23_ae_flicker_mode, regtrace_t23_source_ae_compensation = 128U;
static int t23_aelift_work, t23_aelift_mutex, t23_aelift_ev_lock;
static uint8_t *t23_aelift_saved, saved_res[24];
static void flush_work(int *w) { (void)w; }
static void mutex_lock(int *m) { ++*m; }
static void mutex_unlock(int *m) { --*m; }
static uint32_t regtrace_t23_sensor_held_fps(void) { return held_fps; }
static void t23_aelift_state_copy(bool save) { if (save) memcpy(saved_res, oem__ae_result, 24); else memcpy(oem__ae_result, saved_res, 24); }
static int init_ret;
static int t23_aelift_init(uint32_t w, uint32_t h, uint32_t f)
{ static const uint32_t bin[6] = { 1, 1024, 1024, 1, 1024, 1024 }; (void)w; (void)h; (void)f; memcpy(oem__ae_result, bin, 24); return init_ret; }
static void t23_aelift_fs_drop(void) { }
static int regtrace_t23_call_sensor_exposure(uint32_t p, const char *r) { (void)p; (void)r; return 0; }
static void regtrace_t23_source_apply_total_gain_value(uint32_t a, uint32_t b, bool c, bool d) { (void)a; (void)b; (void)c; (void)d; }
static void regtrace_t23_ev_info_get(struct regtrace_t23_ev_info *e) { (void)e; }
static void t23_aelift_s_max_gain_locked(unsigned a, unsigned b, uint32_t c) { (void)a; (void)b; (void)c; }
static int t23_aelift_s_antiflick_locked(uint32_t h) { (void)h; return 0; }
static void t23x_rec_ae_replay_locked(uint32_t l) { (void)l; }
EOF
	grep '^static unsigned int t23_ae_session_keep' "$1" >> "$W/m.c"
	for f in 'static void t23_aelift_stream_off(void)' 'static uint32_t t23_aelift_max_it(void)' 'static void t23_aelift_session_keep(' 'static void t23_aelift_session_open(void)' 'static void t23_aelift_start(void)'; do
		body "$1" "$f" >> "$W/m.c"
	done
	cat >> "$W/m.c" <<'EOF'
static uint32_t *res = (uint32_t *)oem__ae_result, *flag = (uint32_t *)oem_IspAeFlag;
static int bad;
static void ck(const char *n, uint32_t f0, uint32_t it, uint32_t ag, uint32_t dg, uint32_t sit, uint32_t sag)
{
	if (flag[0] != f0 || res[0] != it || res[1] != ag || res[2] != dg || t23_aelift_it != sit || t23_aelift_again != sag) {
		printf("%s: flag %u res %u %u %u sensor %u %u\n", n, flag[0], res[0], res[1], res[2], t23_aelift_it, t23_aelift_again);
		bad = 1;
	}
}
static void run_ae(uint32_t it, uint32_t ag, uint32_t dg, uint32_t code)
{ flag[0] = flag[9] = 0; t23_ae_start.probe = 0; /* judged */ res[0] = it; res[1] = ag; res[2] = dg; res[3] = 7; t23_aelift_it = it; t23_aelift_again = code; }
static void pause_(unsigned long t) { t23_aelift_stream_off(); jiffies += t; t23_aelift_session_open(); t23_aelift_start(); }
int main(void)
{
	/* after insmod nothing is carried */
	t23_aelift_session_open(); t23_aelift_start(); ck("first", 1, 1, 1024, 1024, 0, 0);
	if (t23_ae_start.armed) { printf("armed without a kept exposure (#2593)\n"); bad = 1; }
	run_ae(2994, 1632, 1025, 200);
	/* a stream restart inside the session resumes, no fast approach */
	t23_aelift_start(); ck("restart", 0, 2994, 1632, 1025, 2994, 200);
	if (flag[9]) { printf("restart: delay lines filled\n"); bad = 1; }
	run_ae(2994, 1632, 1025, 200);
	/* new session: last exposure for the AE and the sensor, fast approach */
	t23_aelift_session_open(); t23_aelift_start(); ck("second", 1, 2994, 1632, 1025, 2994, 200);
	if (!t23_ae_start.armed || t23_ae_start.wait != 3) { printf("light step not armed (#2593)\n"); bad = 1; }
	/* #2650: the first AE run fills the gain delay lines (vendor 0x4acec: IspAeFlag[9]), else the digital gain of the night is on */
	if (flag[9] != 1) { printf("delay lines not filled (#2650)\n"); bad = 1; }
	if (res[3] != 7) { printf("short words not carried\n"); bad = 1; }
	/* a tool that opens and closes the node between two streamers does not lose it */
	run_ae(500, 1024, 1024, 128);
	t23_aelift_session_open(); t23_aelift_session_open(); t23_aelift_start(); ck("tool open", 1, 500, 1024, 1024, 500, 128);
	/* #2591: a night exposure is exact after a pause up to 5 s, half of the longest lines at gain 1 after a longer one */
	oem_sensor_info[0x4c] = 2994 & 0xff; oem_sensor_info[0x4d] = 2994 >> 8;
	run_ae(2994, 8192, 2048, 300); pause_(500); ck("night, 5 s", 1, 2994, 8192, 2048, 2994, 300);
	if (t23_ae_start.probe || t23_ae_start.brief != 1497) { printf("5 s: probe %u brief %u\n", t23_ae_start.probe, t23_ae_start.brief); bad = 1; }
	run_ae(2900, 8192, 2048, 300); pause_(501); ck("night, more than 5 s", 1, 1497, 1024, 1024, 1497, 7);
	if (t23_ae_start.probe != 1497 || t23_ae_start.kept != 2900 * 16) { printf("long: probe %u kept %u\n", t23_ae_start.probe, t23_ae_start.kept); bad = 1; }
	run_ae(1500, 4096, 1024, 300); pause_(3000); ck("evening, 30 s", 1, 1500, 4096, 1024, 1500, 300);
	run_ae(2994, 8192, 2048, 300); t23_aelift_session_open(); t23_ae_start.off_valid = 0; t23_ae_start.live = 0; t23_aelift_start();
	ck("no stream-off seen", 1, 1497, 1024, 1024, 1497, 7);
	/* another frame rate: line units differ, start from the bin */
	run_ae(500, 1024, 1024, 128); held_fps = 0x1000f;
	t23_aelift_session_open(); t23_aelift_start(); ck("other fps", 1, 1, 1024, 1024, 0, 0);
	/* sensor unbind dropped the codes */
	run_ae(500, 1024, 1024, 128); t23_aelift_session_open(); memset(t23_aelift_last, 0, sizeof(t23_aelift_last));
	t23_aelift_start(); ck("other sensor", 1, 1, 1024, 1024, 0, 0);
	/* failed init: nothing sent */
	run_ae(500, 1024, 1024, 128); t23_aelift_session_open(); init_ret = -1; t23_aelift_start(); ck("failed", 0, 1, 1024, 1024, 0, 0);
	/* vendor start */
	init_ret = 0; t23_ae_session_keep = 0; run_ae(500, 1024, 1024, 128);
	t23_aelift_session_open(); t23_aelift_start(); ck("keep 0", 0, 1, 1024, 1024, 0, 0);
	if (flag[9]) { printf("vendor start: delay lines filled\n"); bad = 1; }
	if (t23_aelift_mutex) { printf("mutex %d\n", t23_aelift_mutex); bad = 1; }
	return bad;
}
EOF
	"$CC" -w -O1 -I"$D" -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { head -5 "$W/cc.log"; return 3; }
	"$W/m"
}

if [ $mut -eq 0 ]; then
	guard "$C" || { echo "$N: FAIL (sensor unbind keeps the last exposure)"; exit 1; }
	offguard "$C" || { echo "$N: FAIL (the stream-off is not seen)"; exit 1; }
	model "$G" || { echo "$N: FAIL"; exit 1; }
	echo "$N: OK"; exit 0
fi
model "$G" > /dev/null || { echo "$N: base already fails"; exit 1; }
bad=0
m() {	# name sed-expr
	sed "$2" "$G" > "$W/g.inc"
	cmp -s "$G" "$W/g.inc" && { echo "$N: mutation '$1' does not apply"; bad=1; return; }
	model "$W/g.inc" > "$W/out"; r=$?
	case $r in 1) ;; *) echo "$N: mutation '$1' NOT caught (rc $r)"; bad=1 ;; esac
}
m default-off 's/^static unsigned int t23_ae_session_keep = 1;/static unsigned int t23_ae_session_keep = 0;/'
m no-fast 's/\[0\] = 1;	\/\* stock fast approach/[0] = 0;	\/* stock fast approach/'
m stale-gain 's/^	((uint32_t \*)(void \*)oem_IspAeFlag)\[9\] = 1;$//'
m no-result 's/^	memcpy(oem__ae_result, carry, sizeof(oem__ae_result));$//'
m no-sensor-it 's/t23_aelift_it = t23_aelift_last\[0\];/(void)0;/'
m no-sensor-again 's/t23_aelift_again = t23_aelift_last\[1\];/(void)0;/'
m tool-open-drops 's/if (t23_aelift_it \&\& t23_aelift_again) {	\/\* #2529 \*\//{/'
m late-carry 's/^	memcpy(carry, oem__ae_result, sizeof(carry));$//; s/^	if (!ret \&\& fresh \&\& t23_ae_session_keep)$/	memcpy(carry, oem__ae_result, sizeof(carry));\n&/'
m not-armed '/tx_isp_ae_start_arm(/d'
m any-fps 's/^	       fps == t23_aelift_init_fps;/	       1;/'
m every-start 's/if (!ret \&\& fresh \&\& t23_ae_session_keep)/if (!ret \&\& t23_ae_session_keep)/'
m failed-init 's/if (!ret \&\& fresh \&\& t23_ae_session_keep)/if (fresh \&\& t23_ae_session_keep)/'
m param-dead 's/if (!ret \&\& fresh \&\& t23_ae_session_keep)/if (!ret \&\& fresh)/'
m no-on '/tx_isp_ae_start_on(&t23_ae_start, jiffies, HZ);/d'
m no-off '/tx_isp_ae_start_off(&t23_ae_start, jiffies);/d'
m probe-word 's/oem_sensor_info + 0x4c/oem_sensor_info + 0x4a/'
m probe-no-code 's/^		t23_aelift_again = code;$//'
m probe-no-it 's/^		t23_aelift_it = lines;$//'
m probe-no-result 's/^		res\[0\] = lines;$//'
m probe-no-gain 's/^		res\[1\] = res\[2\] = 1U << q;$//'
m kept-no-dgain 's/ \* carry\[2\]) >> q)/) )/'
sed '/^            t23_aelift_stream_off();/d' "$C" > "$W/c.c"
offguard "$C" && ! offguard "$W/c.c" || { echo "$N: stream-off call not guarded"; bad=1; }
sed '/memset(t23_aelift_last, 0/d' "$C" > "$W/c.c"
guard "$W/c.c" && { echo "$N: mutation 'unbind' NOT caught"; bad=1; }
[ $bad -eq 0 ] && echo "$N: 23 mutations caught"; exit $bad
