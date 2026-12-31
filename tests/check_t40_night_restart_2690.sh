#!/bin/sh
# check_t40_night_restart_2690.sh [--mutate] [source]   (openimp #2690)
# T40: every session starts in day mode, night set before or after the stream start of a later session works.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40/tx_isp_t40_recovered.c}; n=check_t40_night_restart_2690
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	{ grep '^#define T40_CSC_D030_' "$1"; grep '^struct t40_tuning_entry ' "$1"
	  for x in 'int32_t isp_core_tuning_clear(' 'static void t40_dn_csc_request(' 'static int regtrace_t40_running_mode_apply(' \
		'static int regtrace_t40_tuning_set_running_mode(' 'static void t40_runmode_to_day(' 'static void t40_runmode_session_end(' \
		'static void t40_runmode_bank_loaded(' 'static void regtrace_t40_core_slake_reset('; do fn "$1" "$x"; done; } > "$W/fn.h"
	awk '/^    if \(!path_arg\)/{p=1} p&&/mutex_unlock/{exit} p' "$1" > "$W/load.h"	# regtrace_tiziano_load_parameters_safe
	fn "$1" 'static int regtrace_isp_block_init_once(' | awk '/^    if \(t40_runmode_pending_valid\)/{p=1} p{print} p&&/^    }/{exit}' > "$W/wait.h"
	[ -s "$W/load.h" ] && [ -s "$W/wait.h" ] || { echo "$n: bank load or waiting mode not found"; return 1; }
	${CC:-cc} -w -O1 -fno-strict-aliasing -no-pie -fno-pie -I"$W" -o "$W/t" "$H/t40_night_restart_2690_host.c" 2> "$W/err" || { head -3 "$W/err"; return 2; }
	timeout 60 "$W/t"
}
run "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		run "$W/m.c" > /dev/null 2>&1; [ $? = 1 ] || { echo "$n: mutant not caught or not built: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
/^static void regtrace_t40_core_slake_reset/,/^}/s/^    t40_runmode_session_end();/    ;/
/^        t40_runmode_bank_loaded();/d
/^static void t40_runmode_to_day/,/^}/s/WRITE_ONCE(regtrace_running_mode, 0U);/;/
/^static void t40_runmode_to_day/,/^}/s/WRITE_ONCE(day_night, 0U);/;/
/^static void t40_runmode_to_day/,/^}/s/isp_core_tuning_clear(.*;/;/
/^static void t40_runmode_session_end/,/^}/s/t40_runmode_pending_valid = false;/;/
/^static void t40_runmode_bank_loaded/,/^}/s/ || regtrace_isp_block_init_ran//
/^static void t40_runmode_bank_loaded/,/^}/s/t40_runmode_pending_valid = true;/;/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
