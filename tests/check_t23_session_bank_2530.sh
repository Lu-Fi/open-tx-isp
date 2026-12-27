#!/bin/sh
# check_t23_session_bank_2530.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2530)
# AE zone weights, AE ROI, antiflicker, gamma and AWB zone weights of an ended process must not reach the next session:
# stock reads the bin again in every tisp_init (tiziano_load_parameters, tx-isp-t23.ko 0x17130).  Host model: the real
# t23_sess_* functions on two banks and the working copy; the ranges are checked against the offsets the setters write.
# Source guard: every setter keeps the bin first (outside t23_aelift_mutex), the first open restores.
N=check_t23_session_bank_2530
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-$(dirname "$0")/../driver/t23}
[ -r "$D/tx_isp_t23_core.c" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && $0 !~ /;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
before() { awk -v a="$1" -v b="$2" 'index($0, a) && !x {x=NR} index($0, b) && !y {y=NR} END{exit !(x && y && x < y)}'; }
run() {	# run <dir>
	c=$1/tx_isp_t23_core.c; e=$1/tx_isp_t23_tuning_ext.inc; g=$1/tx_isp_t23_ae_oem_glue.inc
	body "$e" 'static long t23x_ae_weight_set(' > "$W/b"
	before 't23_sess_keep();' 'mutex_lock(&t23_aelift_mutex);' < "$W/b" && before 't23_sess_keep();' 't23x_tparams_put(' < "$W/b" || { echo "AE weights: bin not kept before the AE mutex"; return 1; }
	body "$e" 'static long t23x_awb_zone_weight(' | before 't23_sess_keep();' 't23x_tparams_put(' || { echo "AWB zone weights: bin not kept"; return 1; }
	body "$e" 'static long t23x_gamma(' | before 't23_sess_keep();' 't23x_tparams_put(' || { echo "gamma: bin not kept"; return 1; }
	awk '/case REGTRACE_TISP_CTRL_POWER_LINE:/{p=1} p{print} p&&/regtrace_t23_ae_set_antiflicker/{exit}' "$c" | before 't23_sess_keep();' 't23_aelift_s_antiflick(' || { echo "antiflicker: bin not kept"; return 1; }
	[ "$(grep -c 't23x_tparams_put(T23X' "$e")" = 5 ] || { echo "a new bank writer: add its range and t23_sess_keep()"; return 1; }
	body "$c" 'static int regtrace_tx_isp_open(' | before 'atomic_inc_return(&regtrace_tx_isp_open_count) == 1' 't23_sess_restore();' || { echo "the first open does not restore"; return 1; }
	b=$(body "$g" 'static void t23_aelift_session_open(void)')
	for x in 'memset(t23_aelift_max_set, 0, sizeof(t23_aelift_max_set));' 'regtrace_t23_ae_flicker_mode = 0;' 't23_aelift_flicker_pend = false;'; do
		case $b in *"$x"*) ;; *) echo "session open: $x missing"; return 1 ;; esac
	done
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define T23_TPARAMS_ACTIVE_OFFSET 0x13100U
#define BANK 0x4000
static uint8_t tparams[0x13100 + BANK];
static uintptr_t tparams_day, tparams_night, t23_sess_bank[2];
static const unsigned char *regtrace_t23_source_active_bank;
static int regtrace_t23_bank_mutex;
static void mutex_lock(int *m) { ++*m; }
static void mutex_unlock(int *m) { --*m; }
EOF
	grep '^#define T23X_TP_' "$1/tx_isp_t23_tuning_ext.h"
	awk '/^static const struct [{] uint16_t off, len; [}] t23_sess_range/{p=1} p{print} /^static uint8_t t23_sess_bin/{exit}' "$c"
	for f in 'static void t23_sess_copy(' 'static void t23_sess_keep(void)' 'static void t23_sess_restore(void)'; do body "$c" "$f"; done
	cat <<'EOF'
static uint8_t d[BANK], n[BANK], cu[BANK], d0[BANK], n0[BANK], *act = tparams + 0x13100;
static const struct { unsigned off, len; } w[] = {	/* what the setters write (bank offsets) */
	{ 0x13348 - 0x13100, 12 }, { 0x13354 - 0x13100, 24 }, { T23X_TP_AE_ZONE_WEIGHT - T23X_TP_BANK_BASE, 900 }, { T23X_TP_AE_ROUI_WEIGHT - T23X_TP_BANK_BASE, 900 },
	{ T23X_TP_AE_ROI_WEIGHT - T23X_TP_BANK_BASE, 900 }, { T23X_TP_AWB_ZONE_WEIGHT - T23X_TP_BANK_BASE, 900 }, { T23X_TP_GAMMA - T23X_TP_BANK_BASE, 258 } };
static void set(int v)
{ unsigned i; t23_sess_keep(); for (i = 0; i < ARRAY_SIZE(w); i++) { memset(d + w[i].off, v, w[i].len); memset(n + w[i].off, v, w[i].len); memset(act + w[i].off, v, w[i].len); } }
#define CK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
int main(void)
{
	unsigned i;
	for (i = 0; i < BANK; i++) { d0[i] = d[i] = i * 7 + 1; n0[i] = n[i] = i * 11 + 3; cu[i] = i * 13 + 5; }
	tparams_day = (uintptr_t)d; tparams_night = (uintptr_t)n;
	/* nothing set: nothing written, not even the working copy */
	regtrace_t23_source_active_bank = d; memset(act, 9, BANK); t23_sess_restore(); CK(act[840] == 9, "restore without a set");
	/* two sets, day active */
	memcpy(act, d, BANK); set(77); set(78); t23_sess_restore();
	CK(!memcmp(d, d0, BANK), "day bank"); CK(!memcmp(n, n0, BANK), "night bank"); CK(!memcmp(act, d0, BANK), "working copy, day");
	/* night active, then a custom bank active (the setters do not write it) */
	memcpy(act, n, BANK); regtrace_t23_source_active_bank = n; set(5); t23_sess_restore(); CK(!memcmp(act, n0, BANK), "working copy, night"); CK(!memcmp(d, d0, BANK), "day bank 2");
	memcpy(act, cu, BANK); regtrace_t23_source_active_bank = cu; set(6); t23_sess_restore(); CK(!memcmp(act, cu, BANK), "working copy, custom");
	/* no bin loaded */
	tparams_day = tparams_night = 0; regtrace_t23_source_active_bank = NULL; t23_sess_keep(); t23_sess_restore();
	CK(!regtrace_t23_bank_mutex, "mutex"); return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -fsanitize=undefined,bounds -fno-sanitize-recover=all -o "$W/m" "$W/m.c" 2> "$W/cc.log" || "$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { head -3 "$W/cc.log"; return 3; }
	"$W/m"
}
if [ $mut -eq 0 ]; then run "$D" || { echo "$N: FAIL"; exit 1; }; echo "$N: OK"; exit 0; fi
run "$D" > /dev/null || { echo "$N: base already fails"; exit 1; }
k=0; t=0
while IFS='|' read -r l f m; do
	t=$((t + 1)); rm -rf "$W/d"; mkdir "$W/d"; cp "$D/tx_isp_t23_core.c" "$D/tx_isp_t23_tuning_ext.inc" "$D/tx_isp_t23_tuning_ext.h" "$D/tx_isp_t23_ae_oem_glue.inc" "$W/d/"
	sed -i "$m" "$W/d/$f"; cmp -s "$W/d/$f" "$D/$f" && { echo "$N: mutation $l does not apply"; exit 1; }
	run "$W/d" > "$W/out"; r=$?
	if [ $r = 1 ]; then k=$((k + 1)); else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
no_flicker_range|tx_isp_t23_core.c|s/    { 584, 36 }, /    { 584, 12 }, /
roi_short|tx_isp_t23_core.c|s/{ 840, 2700 }/{ 840, 1800 }/
gamma_short|tx_isp_t23_core.c|s/{ 0x2898, 258 }/{ 0x2898, 256 }/
no_working_copy|tx_isp_t23_core.c|s/any \&\& active \&\& i < ARRAY_SIZE(t23_sess_range)/any \&\& active \&\& i < 0/
copy_always|tx_isp_t23_core.c|s/any \&\& active \&\& i </active \&\& i </
keep_every_set|tx_isp_t23_core.c|/^static void t23_sess_keep(void)$/,/^}/s/ || t23_sess_bank\[i\] == bank//
day_only|tx_isp_t23_core.c|/^static void t23_sess_restore/,/^}/s/i < 2U/i < 1U/
ae_not_kept|tx_isp_t23_tuning_ext.inc|/^static long t23x_ae_weight_set/,/^}/s/t23_sess_keep();//
gamma_not_kept|tx_isp_t23_tuning_ext.inc|/^static long t23x_gamma/,/^}/s/t23_sess_keep();//
awb_not_kept|tx_isp_t23_tuning_ext.inc|/^static long t23x_awb_zone_weight/,/^}/s/t23_sess_keep();//
flicker_not_kept|tx_isp_t23_core.c|/case REGTRACE_TISP_CTRL_POWER_LINE:/,/regtrace_t23_ae_set_antiflicker/s/t23_sess_keep();//
open_no_restore|tx_isp_t23_core.c|/^static int regtrace_tx_isp_open/,/^}/s/t23_sess_restore();//
max_gain_stays|tx_isp_t23_ae_oem_glue.inc|/^static void t23_aelift_session_open/,/^}/s/memset(t23_aelift_max_set.*$//
flicker_mode_stays|tx_isp_t23_ae_oem_glue.inc|/^static void t23_aelift_session_open/,/^}/s/regtrace_t23_ae_flicker_mode = 0;//
MUT
[ $k = $t ] || { echo "$N --mutate: FAILED ($k of $t)"; exit 1; }
echo "$N --mutate: $k/$t source mutations killed"
