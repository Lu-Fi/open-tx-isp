#!/bin/sh
# check_t23_bank_flags_2687.sh [--mutate] [driver/t23]   (openimp #2686, #2687, #2688)
#
# Register 0xc follows the switches of the running bank and the white balance grid has the stock zone sizes (tx-isp-t23.ko
# md5 8237acb1: tisp_day_or_night_s_ctrl 0x64c48, tiziano_awb_init 0x20418).  Bits: 15 YDNS, 16 BCSH, 17 SDNS; MDNS has none.
# Source check always; tools/ko_emu/oracle_t23_bank_flags.py with T23_OEM_KO + T23_KBUILD_CMD + python3 unicorn/pyelftools.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=$(cd "${1:-$H/../driver/t23}" && pwd)/tx_isp_t23_core.c; nm=check_t23_bank_flags_2687
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT; orc=0
[ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_KBUILD_CMD:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null && orc=1
body() { awk -v s="$2" '$0 == s {p = 1} p {print} p && /^}/ {exit}' "$1" | tr -s ' \n' ' '; }
src() {
	b=$(body "$1" "static uint32_t regtrace_t23_source_bypass_forced_off(void)")
	[ -n "$b" ] || { echo "$nm: regtrace_t23_source_bypass_forced_off not found"; return 1; }
	echo "$b" | grep -qE 'BIT\((15|16|17)\)' && { echo "$nm: YDNS / BCSH / SDNS switched on against the bank"; return 1; }
	b=$(body "$1" "static uint32_t regtrace_t23_source_bypass_forced_on(void)")
	echo "$b" | grep -qE 'BIT\((15|16)\)' && { echo "$nm: YDNS / BCSH parked for another block"; return 1; }
	echo "$b" | grep -qF '!regtrace_t23_source_sdns_internal_enable) mask |= BIT(17);' || { echo "$nm: a parked SDNS is not bit 17"; return 1; }
	b=$(body "$1" "static void regtrace_t23_source_awb_write_stats_startup(void)")
	echo "$b" | grep -qF 'regtrace_t23_source_sensor_height, false);' || { echo "$nm: the AWB grid spreads the rest"; return 1; }
}
oracle() { # SRC.c [cases]: 0 equal, 1 differs, 2 no result
	(cd "$H" && T23_CORE_O_CFLAGS=-fkeep-static-functions sh ./t23_core_o.sh "$W/o.o" "$1") >"$W/b.log" 2>&1 || { tail -3 "$W/b.log"; return 2; }
	python3 "$H/../tools/ko_emu/oracle_t23_bank_flags.py" "$T23_OEM_KO" "$W/o.o" --n "${2:-150}" >"$W/o.log" 2>&1
	rc=$?; grep -q '^oracle_t23_bank_flags: [0-9]* switches' "$W/o.log" || { tail -3 "$W/o.log"; return 2; }
	return $rc
}
if [ $mut = 1 ]; then
	bad=0; n=0
	m() { # NAME PERL KEY: the source check or the oracle must fail, the oracle with KEY
		n=$((n + 1)); perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		if [ $orc = 1 ] && [ "$4" != source ]; then
			oracle "$W/m.c" 0; r=$?
			[ $r = 1 ] && grep -q "'$3': [1-9]" "$W/o.log" && return
			echo "mutant $1: oracle rc $r: $(tail -1 "$W/o.log")"; bad=1
		elif [ "$4" != oracle ]; then
			src "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
		fi
	}
	OFF='(static uint32_t regtrace_t23_source_bypass_forced_off\(void\)\n\{\n    uint32_t mask = 0)'
	m bcsh_on "s/$OFF/\$1 | BIT(16)/" switch
	m ydns_on "s/$OFF/\$1 | BIT(15)/" switch source
	m sdns_on "s/$OFF/\$1 | BIT(17)/" restart source
	m awb_rest 's/(0xb000U, regtrace_t23_source_sensor_width,\n +regtrace_t23_source_sensor_height, )false/${1}true/' grid
	m day_flags 's/regtrace_t23_source_active_bank != \(const unsigned char \*\)tparams_day\) \{\n        memcpy/0) {\n        memcpy/' restart oracle
	[ $bad = 0 ] && echo "$nm --mutate: $n mutants fail ($([ $orc = 1 ] && echo 'oracle; ydns_on, sdns_on source check' || echo 'source check, day_flags not run'))"
	exit $bad
fi
src "$f" || exit 1
echo "$nm: source ok"
[ $orc = 1 ] || { echo "$nm: oracle SKIP (T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing)"; exit 0; }
oracle "$f"; r=$?; [ $r = 2 ] || tail -5 "$W/o.log"
exit $r
