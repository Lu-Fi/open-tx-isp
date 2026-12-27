#!/bin/sh
# check_t23_iq_lows_2109.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2109)
# CCM: the live blend against 300 results of the vendor tiziano_ct_ccm_interpolation (tx-isp-t23.ko 0x22cf4,
# t23_ccm_interp_vendor.txt, made by tools/ko_emu/oracle_t23_ccm_interp.py); every CT is taken (stock has no range
# check); the _ccm_dp_cfg registers follow every full commit (stock 0x22ae0 with ccm_real = 1).
# LSC: the gain flag is cleared after a LUT write (stock 0x21d00).  AWB: no CT range gate before CCM / LSC / BCSH / CLM
# (stock tisp_ct_update 0x1619c).  WaitFrame: two waiters, each gets its frame.  GetEVAttr: no rate = 0 us.
N=check_t23_iq_lows_2109
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}
[ -r "$D/tx_isp_t23_core.c" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/{q=0} q&&/{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"; }
run() {	# run <dir>
	c=$1/tx_isp_t23_core.c; e=$1/tx_isp_t23_tuning_ext.inc; g=$1/tx_isp_t23_ae_oem_glue.inc; a=$1/tx_isp_t23_awb_runtime.inc
	grep -qE 'result\.ct (>=|<=|<|>) [0-9]+U' "$a" && { echo "AWB: CT range gate"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#define __always_inline inline
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define KERN_INFO ""
#define printk(...) ((void)0)
#define printk_ratelimited(...) ((void)0)
#define ACCESS_ONCE(x) (*(volatile typeof(x) *)&(x))
#define REGTRACE_T23_CCM_EV_GATE 0x28U
#define spin_lock_irqsave(l, f) ((f) = 0, (void)(l))
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
static uint32_t regtrace_t23_ccm_profile_ct[4], regtrace_t23_ccm_profile_a[9], regtrace_t23_ccm_profile_t[9], regtrace_t23_ccm_profile_d[9], regtrace_t23_ccm_profile_d2[9];
static uint32_t regtrace_t23_ccm_profile_dp[5] = { 1, 40, 8, 3, 4 };
static uint32_t regtrace_t23_source_ccm_last_ev, regtrace_t23_source_ccm_last_saturation, regtrace_t23_source_ccm_runtime_ct, regtrace_t23_source_ccm_last_ct, regtrace_t23_source_ccm_event_count;
static uint32_t regs[0x30000 / 4], nw[0x30000 / 4];
static void system_reg_write(uint32_t r, uint32_t v) { regs[r / 4] = v; nw[r / 4]++; }
static uint32_t regtrace_t23_ccm_saturation(uint32_t e) { (void)e; return 256; }
static uint32_t regtrace_t23_absdiff_u32(uint32_t a, uint32_t b) { return a > b ? a - b : b - a; }
static int32_t last_m[9];
static void cm_control(int32_t *m, uint32_t s, int32_t *o) { (void)s; memcpy(o, m, 36); memcpy(last_m, m, 36); }
static int regtrace_t23_source_ccm_commit_gated(uint32_t ct, uint32_t ev_q10, bool real);
EOF
	for f in 'static int32_t regtrace_t23_ccm_signed14(' 'static int32_t regtrace_t23_ccm_blend('; do body "$c" "$f"; done
	echo 'static __always_inline uint32_t'; body "$c" 'regtrace_t23_ccm_interpolate('
	for f in 'static void regtrace_t23_ccm_write_dp(' 'static int regtrace_t23_source_ccm_commit(' 'static int regtrace_t23_source_ccm_commit_gated('; do body "$c" "$f"; done
	cat <<'EOF'
/* LSC */
static uintptr_t lsc_gain_update_flag; static unsigned lsc_count, regtrace_t23_source_lsc_gain_events, regtrace_t23_source_lsc_mesh_scale, regtrace_t23_source_lsc_runtime_ct, regtrace_t23_source_lsc_lut_num = 3;
static bool regtrace_t23_source_lsc_update_pending; static int regtrace_t23_lsc_lut_lock; static uint32_t lsc_gain_curr, gain_old, lsc_mesh_str[9];
static int regtrace_t23_source_lsc_initialize_tables(void) { return 0; }
static uintptr_t tisp_lsc_judge_gain_update_flag(void) { if (lsc_gain_update_flag == 1) return 0; if (gain_old == lsc_gain_curr) return 0; gain_old = lsc_gain_curr; return 1; }
static uint32_t tisp_simple_intp(uint32_t a, uint32_t b, void *t) { (void)b; (void)t; return a; }
static uint32_t regtrace_t23_lsc_word_for_ct(uint32_t i, uint32_t ct) { return i + ct; }
static uint32_t regtrace_t23_lsc_scale_word(uint32_t v, uint32_t b, uint32_t s) { (void)v; (void)b; return s; }
EOF
	body "$c" 'int32_t tisp_lsc_write_lut_datas(void)'
	cat <<'EOF'
/* WaitFrame: the other thread runs inside the wait macro */
#define T23X_WAIT_FRAME_BYTES 16
#define LONG_MAX 0x7fffffffL
#define MAX_SCHEDULE_TIMEOUT LONG_MAX
#define DECLARE_WAIT_QUEUE_HEAD(x) int x
#define DEFINE_SPINLOCK(x) int x
#define wake_up_interruptible(q) ((void)(q))
static void (*during)(void);
static uint32_t ublk[4];
#define wait_event_interruptible_timeout(q, cond, t) ({ (void)(q); if (during) { void (*f_)(void) = during; during = NULL; f_(); } (cond) ? 5L : 0L; })
static long regtrace_t23_copy_in(void *d, uint32_t u, size_t n) { (void)u; memcpy(d, ublk, n); return 0; }
static long regtrace_t23_copy_out(uint32_t u, const void *s, size_t n) { (void)u; memcpy(ublk, s, n); return 0; }
static long t23x_wait_frame_result(long w, int cond) { return w > 0 || cond ? 0 : -ETIMEDOUT; }
EOF
	awk '/^static DECLARE_WAIT_QUEUE_HEAD\(t23x_frame_wq\)/{p=1} p&&/^static void/{exit} p{print}' "$e"
	body "$e" 'static void t23x_frame_done_wakeup('; body "$e" 'static long t23x_wait_frame(uint32_t uptr)'
	cat <<'EOF'
/* GetEVAttr */
#undef noinline
#define noinline
#define __used
static uint8_t oem_tisp_ae_ctrls[176], oem_sensor_info[156];
static uint64_t LA_tisp_log2_fixed_to_fixed(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint64_t LA_fix_point_mult2_32(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static int div0; static uint32_t *stkp;
static uint64_t LA_fix_point_div_64(uint32_t a, uint32_t b, uint32_t lo, uint32_t hi, uint32_t sp) { uint32_t *s = stkp; uint64_t n = (uint64_t)hi << 32 | lo; if (!s[4]) { div0 = 1; return 77; } return n / s[4]; }
EOF
	body "$g" 'static noinline __used uint32_t t23_aelift_g_ev_attr(' | sed 's/^	uint64_t num;/	uint64_t num; stkp = stk;/'
	cat <<'EOF'
static void one_frame(void) { t23x_frame_done_wakeup(); }
static long second; static void frame_then_second(void) { t23x_frame_done_wakeup(); during = one_frame; second = t23x_wait_frame(0); }
#define CK(c, ...) do { if (!(c)) { printf(__VA_ARGS__); printf("\n"); return 1; } } while (0)
int main(int ac, char **av)
{
	FILE *f = fopen(av[1], "r"); int v[50], i, n = 0; uint32_t w[40];
	(void)ac; if (!f) return 3;
	for (;; n++) {
		for (i = 0; i < 50 && fscanf(f, "%d", &v[i]) == 1; i++) ;
		if (i < 50) break;
		for (i = 0; i < 4; i++) regtrace_t23_ccm_profile_ct[i] = v[1 + i];
		for (i = 0; i < 9; i++) { regtrace_t23_ccm_profile_a[i] = v[5 + i] & 0x3fff; regtrace_t23_ccm_profile_t[i] = v[14 + i] & 0x3fff; regtrace_t23_ccm_profile_d[i] = v[23 + i] & 0x3fff; regtrace_t23_ccm_profile_d2[i] = v[32 + i] & 0x3fff; }
		CK(regtrace_t23_source_ccm_commit(v[0], 1024) == 0, "CCM: CT %d refused", v[0]);
		for (i = 0; i < 9; i++) CK(last_m[i] == v[41 + i], "CCM case %d word %d: %d, vendor %d", n, i, last_m[i], v[41 + i]);
		CK((regs[0x5004 / 4] & 0x3fff) == (uint32_t)(v[41] & 0x3fff), "CCM register");
	}
	CK(n == 300, "%d vendor cases", n);
	CK(regs[0x5018 / 4] == (40u << 16 | 1u << 12 | 8) && regs[0x501c / 4] == 1 && regs[0x5020 / 4] == (4u << 16 | 3), "CCM dp words %x %x %x", regs[0x5018 / 4], regs[0x501c / 4], regs[0x5020 / 4]);
	regtrace_t23_ccm_profile_dp[1] = 20; regtrace_t23_ccm_profile_dp[2] = 4;	/* another bank */
	regtrace_t23_source_ccm_commit(5000, 0); CK(regs[0x5018 / 4] == (20u << 16 | 1u << 12 | 4) && regs[0x501c / 4] == 2, "CCM dp after a bank change");
	i = nw[0x5018 / 4]; regtrace_t23_source_ccm_commit_gated(5000, 0, false); CK(nw[0x5018 / 4] == (uint32_t)i, "CCM dp written by a CT step");
	for (i = 1; i < 6; i++) { lsc_gain_curr = i << 16; tisp_lsc_write_lut_datas(); CK(regs[0x28000 / 4] == (uint32_t)i, "LSC strength late at gain step %d", i); }
	during = one_frame; CK(t23x_wait_frame(0) == 0, "WaitFrame lost its frame");
	during = NULL; CK(t23x_wait_frame(0) == -ETIMEDOUT, "WaitFrame without a frame");
	during = frame_then_second; CK(t23x_wait_frame(0) == 0 && second == 0, "WaitFrame: second waiter took the wake-up");
	*(uint32_t *)(oem_sensor_info + 0x30) = 1; 	*(uint32_t *)(oem_tisp_ae_ctrls + 12) = 500; *(uint16_t *)(oem_sensor_info + 0x4a) = 1000; t23_aelift_g_ev_attr(w); CK(!div0 && w[4] == 0, "GetEVAttr divides by 0");
	*(uint32_t *)(oem_sensor_info + 0x30) = 25u << 16 | 1; t23_aelift_g_ev_attr(w); CK(w[4] == 20000, "exposure %u us", w[4]);
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { grep -m5 error "$W/cc.log"; return 3; }
	"$W/m" "$H/t23_ccm_interp_vendor.txt"
}
if [ $mut -eq 0 ]; then run "$D" || { echo "$N: FAIL"; exit 1; }; echo "$N: OK"; exit 0; fi
run "$D" > /dev/null || { echo "$N: base already fails"; exit 1; }
k=0; t=0
while IFS='|' read -r l f m; do
	t=$((t + 1)); rm -rf "$W/d"; mkdir "$W/d"; cp "$D"/tx_isp_t23_core.c "$D"/tx_isp_t23_tuning_ext.inc "$D"/tx_isp_t23_ae_oem_glue.inc "$D"/tx_isp_t23_awb_runtime.inc "$W/d/"
	sed -i "$m" "$W/d/$f"; cmp -s "$W/d/$f" "$D/$f" && { echo "$N: mutation $l does not apply"; exit 1; }
	run "$W/d" > "$W/out"; r=$?
	if [ $r = 1 ]; then k=$((k + 1)); else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
blend_q12|tx_isp_t23_core.c|/^static int32_t regtrace_t23_ccm_blend/,/^}/s/(high - low) \* dist \/ span/(high - low) * ((dist << 12) \/ span) >> 12/
blend_sign|tx_isp_t23_core.c|/^static int32_t regtrace_t23_ccm_blend/,/^}/s/return low - /return low + /
ct_refused|tx_isp_t23_core.c|s/^    region = regtrace_t23_ccm_interpolate(ct, matrix);/    if (ct < 1500U) return -EINVAL;\n&/
dp_only_start|tx_isp_t23_core.c|/^static int regtrace_t23_source_ccm_commit(/,/^}/s/regtrace_t23_ccm_write_dp();//
dp_order|tx_isp_t23_core.c|s/(regtrace_t23_ccm_profile_dp\[4\] << 16)/(regtrace_t23_ccm_profile_dp[3] << 16)/
lsc_flag_kept|tx_isp_t23_core.c|s/^    lsc_gain_update_flag = 0;.*$//
awb_gate|tx_isp_t23_awb_runtime.inc|s/^        if (regtrace_t23_source_bcsh_events) {/        if (regtrace_t23_source_bcsh_events \&\& result.ct >= 2000U) {/
wait_start|tx_isp_t23_tuning_ext.inc|s/ACCESS_ONCE(t23x_frame_seq) != start,/ACCESS_ONCE(t23x_frame_seq) == start,/
wait_result|tx_isp_t23_tuning_ext.inc|s/cond = (uint32_t)cnt != start;/cond = 1;/
no_count|tx_isp_t23_tuning_ext.inc|s/^	t23x_frame_seq = (uint32_t)t23x_frame_cnt;//
ev_div0|tx_isp_t23_ae_oem_glue.inc|s/^	if (!stk\[4\]) {.*$/	if (0) {/
ev_num|tx_isp_t23_ae_oem_glue.inc|/^	if (!stk\[4\]) {/,/^	}/s/num = 0;//
MUT
[ $k = $t ] || { echo "$N --mutate: FAILED ($k of $t)"; exit 1; }
echo "$N --mutate: $k/$t source mutations killed"
