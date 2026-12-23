#!/bin/sh
# check_t23_mdns_now_1775.sh [--mutate]   (Lu-Fi/openimp #1775)
# The auto oracle (oracle_auto / specgen) runs tisp_s_mdns_ratio without module init, so our five MDNS *_now pointer
# words are 0 there (the vendor's are relocated .data words; ours are set by regtrace_patch_relocated_data()).  The spec
# gets them as ptr globals from tools/ko_emu/specgen_globals.tsv, and specgen only sees a global the function reaches
# through HI16/LO16 relocations.  Guards both halves:
#  - specgen._globals_tsv() maps each *_now name to ('ptr', 36) limited to tisp_s_mdns_ratio
#  - tisp_s_mdns_ratio loads each *_now word directly ("*(uint32_t **)<name>") and keeps no static address table
# --mutate: an entry dropped, a wrong size, and the static table back must each fail.
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
NOW="mdns_y_sad_ave_thres_array_now mdns_y_sta_ave_thres_array_now mdns_y_sad_ass_thres_array_now mdns_y_sta_ass_thres_array_now mdns_y_ref_wei_b_min_array_now"

check() {   # check <ko_emu dir> <core.c>
	python3 - "$1" "$NOW" <<'EOF' || return 1
import sys, os
sys.path.insert(0, sys.argv[1])
import specgen
bad = 0
for n in sys.argv[2].split():
    if specgen.GLOBALS.get(n) != ('ptr', 36) or specgen.FNSCOPE.get(n) != {'tisp_s_mdns_ratio'}:
        print('FAIL specgen_globals.tsv: %s -> %s scope %s' % (n, specgen.GLOBALS.get(n), specgen.FNSCOPE.get(n))); bad = 1
sys.exit(bad)
EOF
	body=$(awk '/^int32_t tisp_s_mdns_ratio\(uint32_t ratio\)$/{f=1} f{print} f&&/^}$/{exit}' "$2")
	[ -n "$body" ] || { echo "FAIL tisp_s_mdns_ratio not found"; return 1; }
	for n in $NOW; do
		printf '%s\n' "$body" | grep -qF "*(uint32_t **)$n" || { echo "FAIL tisp_s_mdns_ratio: no direct load of $n"; return 1; }
	done
	if printf '%s\n' "$body" | grep -q 'static [^=]*\*const now\['; then
		echo "FAIL tisp_s_mdns_ratio: static address table of the *_now words (specgen cannot see them)"; return 1
	fi
	return 0
}

ko="$root/tools/ko_emu"
core="$root/driver/t23/tx_isp_t23_core.c"
if ! check "$ko" "$core"; then
	echo "check_t23_mdns_now_1775: FAIL"; exit 1
fi
[ "${1:-}" = "--mutate" ] || { echo "check_t23_mdns_now_1775: ok"; exit 0; }

d=$(mktemp -d "${TMPDIR:-/tmp}/mdnsnow.XXXXXX") || exit 1
trap 'rm -rf "$d"' EXIT
mkdir "$d/ko"
cp "$ko"/*.py "$ko"/*.tsv "$ko"/*.txt "$d/ko/" 2>/dev/null
check "$d/ko" "$core" >/dev/null 2>&1 || { echo "check_t23_mdns_now_1775: base copy is red"; exit 1; }
mk=0; mn=0
mut() {   # mut <name> <ko dir> <core.c>
	mn=$((mn + 1))
	if check "$2" "$3" >/dev/null 2>&1; then echo "mutant $1 survived"; else mk=$((mk + 1)); fi
}
cp -r "$d/ko" "$d/m1"; grep -v '^mdns_y_sta_ass_thres_array_now' "$ko/specgen_globals.tsv" >"$d/m1/specgen_globals.tsv"
mut drop-entry "$d/m1" "$core"
cp -r "$d/ko" "$d/m2"; sed 's/^\(mdns_y_sad_ave_thres_array_now\tptr\t\)36/\132/' "$ko/specgen_globals.tsv" >"$d/m2/specgen_globals.tsv"
mut size-32 "$d/m2" "$core"
cp -r "$d/ko" "$d/m3"; sed 's/^\(mdns_y_ref_wei_b_min_array_now\tptr\t36\t\)fn=tisp_s_mdns_ratio/\1fn=tisp_s_3dns_ratio/' "$ko/specgen_globals.tsv" >"$d/m3/specgen_globals.tsv"
mut wrong-scope "$d/m3" "$core"
sed 's/^    uint32_t \*const now\[5\] = {$/    static uint32_t *const now[5] = {/' "$core" >"$d/c4.c"
mut static-table "$d/ko" "$d/c4.c"
sed 's/\*(uint32_t \*\*)mdns_y_sad_ass_thres_array_now/(uint32_t *)mdns_y_sad_ass_thres_array_now/' "$core" >"$d/c5.c"
mut no-load "$d/ko" "$d/c5.c"
echo "check_t23_mdns_now_1775: mutants $mk of $mn killed"
[ "$mk" -eq "$mn" ]
