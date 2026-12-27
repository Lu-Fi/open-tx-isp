#!/bin/sh
# check_t23_awb_bank_2097.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2097)
# The live AWB reads its tables again on every bank change (day/night, custom, SwitchBin), for a new bin and for a
# new ISP session, like stock tiziano_awb_dn_params_refresh (tx-isp-t23.ko 0x203cc: first_frame = 1,
# tiziano_awb_params_refresh).  User zone weights (written into the banks, as stock) end
# with the session: stock reads the bin again.  Host model: the real bodies of regtrace_t23_source_awb_load_bank, _refresh_bank and
# regtrace_t23_source_ccm_select_bank against a loader stub that takes one word from the active bank.
N=check_t23_awb_bank_2097
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); F=${1:-$H/../driver/t23}/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}; command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v re="$1" '$0 ~ re {p=1} p {print} p && /^}/ {exit}' "$2"; }
model() {
	# the new bin and the new session: flag cleared where the banks go and on the first open
	body '^static void regtrace_t23_source_parameter_banks_free[(]void[)]$' "$1" | tr -d '\n' | grep -q 't23_sess_bank\[0\] = t23_sess_bank\[1\] = 0;.*awb_hlil_tuning_loaded = false;' || { echo "bank free keeps the loaded flag or the weight owner"; return 1; }
	body '^static int regtrace_tx_isp_open[(]struct inode' "$1" | awk '/atomic_inc_return/{p=1} p&&/^    }$/{exit} p' |
		tr -d '\n' | grep -q 't23_sess_restore();.*awb_hlil_tuning_loaded = false;' || { echo "a new session keeps the tables or the zone weights of the last one"; return 1; }
	awk '/^static int regtrace_t23_source_core_set_stream_unlocked\(int enable,$/{n++} n==2{print} n==2&&/^}/{exit}' "$1" |
		grep -q 'ret = regtrace_t23_source_awb_load_bank();' || { echo "stream start does not load through awb_load_bank"; return 1; }
	grep -A1 'case REGTRACE_TISP_CTRL_AWB_ZONE_WEIGHT:' "$1" > /dev/null &&
		awk '/case REGTRACE_TISP_CTRL_AWB_ZONE_WEIGHT:/{p=1} p{print} p&&/s_attr_isra_68/{exit}' "$1" | tr -d '\n' | grep -q 't23_sess_keep();[[:space:]]*return apical_isp_awb_zone_weight_s_attr' || { echo "SetAwbZoneWeight does not keep the weights of the bin"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#define KERN_WARNING ""
#define printk(...) ((void)0)
#define ENODEV 19
static uintptr_t tparams_day, tparams_night, t23_sess_bank[2];
struct mutex { int x; }; static struct mutex regtrace_t23_bank_mutex; static int held;
static void mutex_lock(struct mutex *m) { held++; } static void mutex_unlock(struct mutex *m) { held--; }
#define REGTRACE_T23_AWB_ZONE_MESH_OFFSET 0x194cU
#define T23_IQ_HEADER_SIZE 0x18U
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define T23_TPARAMS_ACTIVE_OFFSET 0x13100U
static uint8_t tparams[0x13100 + 0x4000];
static const unsigned char *regtrace_t23_source_active_bank;
static bool regtrace_t23_source_awb_hlil = true, regtrace_t23_source_awb_hlil_tuning_loaded;
static bool regtrace_t23_awb_tol_valid, regtrace_t23_ccm_profile_loaded, regtrace_t23_source_ccm_tuning_init;
static bool regtrace_t23_core_started, regtrace_t23_source_awb_stats_init;
static uint32_t regtrace_t23_awb_hlil_history_count, regtrace_t23_source_ccm_runtime_ct;
static int ccm_ret, table;	/* table: first byte of the bank the AWB tables came from */
static int regtrace_t23_source_awb_profile_bias_load(void) { return 0; }
static int regtrace_t23_source_ccm_load_tuning(void) { return ccm_ret; }
static void regtrace_t23_ccm_user_apply(void) {}
static int regtrace_t23_source_ccm_commit(uint32_t a, uint32_t b) { return 0; }
static uint32_t regtrace_t23_ae_ev_q10(void) { return 0; }
static void regtrace_t23_awb_api_load_bank(void) {}
static void t23x_rec_awb_dn_refresh(void) {}
static void t23x_awb_set_hardware_param(void) {}
static int regtrace_t23_source_awb_hlil_load_tuning(void)
{
	if (regtrace_t23_source_awb_hlil_tuning_loaded) return 0;
	table = regtrace_t23_source_active_bank[0];
	if (regtrace_t23_source_active_bank[1]) return -22;
	regtrace_t23_source_awb_hlil_tuning_loaded = true; return 0;
}
EOF
	awk '/^static const struct [{] uint16_t off, len; [}] t23_sess_range/{p=1} p{print} /^static uint8_t t23_sess_bin/{exit}' "$1"
	for re in '^static void t23_sess_copy[(]' '^static void t23_sess_keep[(]void[)]$' '^static void t23_sess_restore[(]void[)]$' '^static int regtrace_t23_source_awb_load_bank[(]void[)]$' '^static void regtrace_t23_source_awb_refresh_bank[(]void[)]$' \
		'^static int regtrace_t23_source_ccm_select_bank[(]const void [*]bank[)]$'; do
		b=$(body "$re" "$1"); [ -n "$b" ] || { echo "function not found: $re" >&2; return 3; }; printf '%s\n' "$b"
	done
	cat <<'EOF'
static int bad;
static void eq(const char *w, long g, long x) { if (g != x) { if (!bad) printf("%s = %ld, want %ld\n", w, g, x); bad = 1; } }
int main(void)
{
	static const unsigned char day[2] = { 1, 0 }, night[2] = { 2, 0 }, rotten[2] = { 3, 1 };
	tparams_day = (uintptr_t)day; regtrace_t23_source_active_bank = day;
	eq("before the first start: rc", regtrace_t23_source_ccm_select_bank(day), 0); eq("nothing loaded", table, 0);
	eq("start", regtrace_t23_source_awb_load_bank(), 0); eq("start table", table, 1);
	regtrace_t23_awb_hlil_history_count = 9; regtrace_t23_awb_tol_valid = true;
	eq("night rc", regtrace_t23_source_ccm_select_bank(night), 0); eq("night table", table, 2);
	eq("first frame after the switch (history)", regtrace_t23_awb_hlil_history_count, 0); eq("first frame (target)", regtrace_t23_awb_tol_valid, 0);
	eq("bank night", regtrace_t23_source_active_bank == night, 1);
	ccm_ret = -5; eq("refused bank rc", regtrace_t23_source_ccm_select_bank(day), -5); eq("refused bank table", table, 2); ccm_ret = 0;
	eq("rotten rc", regtrace_t23_source_ccm_select_bank(rotten), 0); eq("rotten: day tables", table, 1);
	eq("rotten: bank stays", regtrace_t23_source_active_bank == rotten, 1); eq("rotten: loaded", regtrace_t23_source_awb_hlil_tuning_loaded, 1);
	eq("back to day", regtrace_t23_source_ccm_select_bank(day), 0); eq("day table", table, 1);
	{	/* user zone weights end with the session, a bin loaded meanwhile is not touched */
		static uint32_t d[2700], n[2700], d2[2700]; uint32_t *w = d + 0x1934 / 4, *v = n + 0x1934 / 4;
		w[0] = 1; w[224] = 5; v[0] = 2; tparams_day = (uintptr_t)d; tparams_night = (uintptr_t)n;
		t23_sess_keep(); w[0] = w[224] = v[0] = 77; t23_sess_keep(); w[0] = 78; t23_sess_restore();
		eq("day weights back", w[0], 1); eq("last zone back", w[224], 5); eq("night weights back", v[0], 2);
		w[0] = 9; t23_sess_restore(); eq("restored once", w[0], 9); regtrace_t23_source_active_bank = NULL;
		t23_sess_keep(); d2[0x1934 / 4] = 33; tparams_day = (uintptr_t)d2; t23_sess_restore(); eq("other bank untouched", d2[0x1934 / 4], 33);
		eq("bank mutex", held, 0);
	}
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}
out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (AWB tables follow the bank, the bin and the session)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r l m; do
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $l does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $l killed ($(printf '%s\n' "$o" | head -1))"; else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
no_refresh|/^        regtrace_t23_source_awb_refresh_bank();$/d
flag_kept|/^static void regtrace_t23_source_awb_refresh_bank/,/^}/s/tuning_loaded = false;/tuning_loaded = true;/
history_kept|/^static void regtrace_t23_source_awb_refresh_bank/,/^}/s/^    regtrace_t23_awb_hlil_history_count = 0;$//
no_day_fallback|/^static int regtrace_t23_source_awb_load_bank/,/^}/s/^    regtrace_t23_source_active_bank = (const unsigned char \*)tparams_day;$//
fallback_moves_bank|/^static int regtrace_t23_source_awb_load_bank/,/^}/s/^    regtrace_t23_source_active_bank = bank;$//
new_bin_keeps_flag|/^static void regtrace_t23_source_parameter_banks_free/,/^}/s/awb_hlil_tuning_loaded = false;/awb_hlil_tuning_loaded = true;/
session_keeps_flag|/^static int regtrace_tx_isp_open/,/^}/s/awb_hlil_tuning_loaded = false;/awb_hlil_tuning_loaded = true;/
new_bin_keeps_owner|/^static void regtrace_t23_source_parameter_banks_free/,/^}/s/t23_sess_bank\[0\] = t23_sess_bank\[1\] = 0;//
set_does_not_keep|/case REGTRACE_TISP_CTRL_AWB_ZONE_WEIGHT:/,/s_attr_isra_68/s/t23_sess_keep();//
keep_overwrites|/^static void t23_sess_keep/,/^}/s/ || t23_sess_bank\[i\] == bank//
night_forgotten|/^static void t23_sess_restore/,/^}/s/i < 2U/i < 1U/
restore_any_bank|/^static void t23_sess_restore/,/^}/s/ \&\& t23_sess_bank\[i\] == bank//
restore_repeats|/^static void t23_sess_restore/,/^}/s/^        t23_sess_bank\[i\] = 0;$//
MUT
[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
