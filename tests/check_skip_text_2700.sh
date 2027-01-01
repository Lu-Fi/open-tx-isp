#!/bin/sh
# check_skip_text_2700.sh: five checks whose vendor part needs inputs must print skip text
# (tests/skip_detect.sh) when run without them, never a plain pass (openimp #2700).
# Red when one of them passes silently; the selftest leg proves the detector is not blind.
cd "$(dirname "$0")" || exit 1
w=$(mktemp -d "${TMPDIR:-/tmp}/skiptxt.XXXXXX") || exit 1
trap 'rm -rf "$w"' EXIT
bad=0
run() { # name cmd...
	n=$1; shift
	env -i PATH="$PATH" HOME="$HOME" MIPS_OBJDUMP=/nonexistent "$@" > "$w/$n.txt" 2>&1 ||
		{ echo "check_skip_text_2700: $n failed"; tail -3 "$w/$n.txt"; bad=1; return; }
	sh ./skip_detect.sh "$w/$n.txt" || { echo "check_skip_text_2700: $n passed without its vendor part and printed no skip text"; bad=1; }
}
run msc sh ./check_t30_msc_off_void_1223.sh
run vic sh ./check_t30_vic_activate_null_1856.sh
run wdr sh ./check_t31_wdr_state_1813.sh ../driver/t31
run flip sh ./check_t3x_flip_text_1909.sh ../driver/t32
run tstp sh ./t40/tstp_host/run.sh
[ "$bad" = 0 ] && echo "check_skip_text_2700: ok (5 checks print skip text without vendor inputs)"
exit "$bad"
