#!/bin/sh
# check_t41_night_restart_2691.sh [--mutate] [source]   (openimp #2691)
# T41: every session starts in day mode, night set before or after the stream start of a later session works.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t41/tx_isp_t41_recovered.c}; n=check_t41_night_restart_2691
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
run() {
	{ grep -E '^struct t41_(core_tuning_ref|tuning_mode_view) |^#define T41_(CORE_TUNING|TUNING_RUNNING_MODE)\(' "$1"
	  awk 'index($0, "static void t41_runmode_session_end(") == 1 {p=1} p{print} p&&/^}/{exit}' "$1"; } > "$W/fn.h"
	awk '/^int64_t ispcore_core_ops_init\(/ && !/;$/{f=1} f&&/^    if \(!enable\) \{/{p=1} p{print} p&&/^    }/{exit}' "$1" > "$W/off.h"
	[ -s "$W/off.h" ] || { echo "$n: off path not found"; return 2; }
	${CC:-cc} -w -O1 -fno-strict-aliasing -no-pie -fno-pie -I"$H" -I"$W" -o "$W/t" "$H/t41_night_restart_2691_host.c" 2> "$W/err" || { head -3 "$W/err"; return 2; }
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
/^            t41_runmode_session_end(/s/.*/            ;/
/^        if (vinum == 0 && ran)/s/vinum == 0 && //
/^        if (vinum == 0 && ran)/s/ && ran//
/^        bool ran = /s/>= 3/== 3/
/^static void t41_runmode_session_end/,/^}/s/T41_TUNING_RUNNING_MODE(tuning) = 0;/;/
/^static void t41_runmode_session_end/,/^}/s/    if (\*pending != T41_NIGHT_START_MAGIC)//
/^static void t41_runmode_session_end/,/^}/s/\*pending = 0;/;/
/^static void t41_runmode_session_end/,/^}/s/csc_switch = 0;/;/
/^static void t41_runmode_session_end/,/^}/s/day_night = 0;/;/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
