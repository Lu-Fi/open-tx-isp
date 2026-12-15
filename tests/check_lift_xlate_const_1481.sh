#!/bin/sh
# check_lift_xlate_const_1481.sh [driver]   (Lu-Fi/openimp#1481 T23 AE, #1482 T21 ADR)
# Per-frame cost guard for the machine-lifted T23 AE chain and the T21 ADR/AE/defog lift: a stock address
# that is a compile-time constant is resolved at compile time (LIFT_XLATE -> lift_xlate_const), not by a
# lift_xlate() binary search on every access (T23 AE was 1.61x the vendor instructions per frame).
#  - source: driver/include/tx_isp/tx_isp_lift_xlate.h keeps the __builtin_constant_p dispatch, both lifted
#    files include it right after their LIFT_XLATE define, and no T23 AE named address calls lift_xlate()
#    directly;
#  - host (cc): tests/lift_xlate_const_host.py, constant path == lift_xlate() for every address in/around
#    every object of both tables (+ a mutant);
#  - objects (optional, T23_CORE_O / T21_RECOVERED_O = objects of this tree, Kbuild flags, pyelftools):
#    T21: no lift_xlate call at all; T23: lift_xlate only in LA_tisp_ae0_get_hist / LA_tisp_ae0_process_impl
#    (addresses reloaded from the lifted stack frame), at most T23_XLATE_MAX (2) call sites;
#  - cost (optional, T23_OEM_KO + T23_IQ_BIN + T23_CORE_O + XLATE_COST=1, ~10 min): audit/aelift_cost.py,
#    6 scenes x 90 frames SAME and ours/vendor instructions per frame <= 1.1.
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/include/tx_isp/tx_isp_lift_xlate.h" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
INC='#include "../include/tx_isp/tx_isp_lift_xlate.h"'
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0; h=$D/include/tx_isp/tx_isp_lift_xlate.h
	grep -q '__builtin_constant_p(lift_xv_) ? lift_xlate_const(lift_xv_)' "$h" || { echo "check_lift_xlate_const: LIFT_XLATE without the constant dispatch"; n=$((n + 1)); }
	grep -q '^#pragma GCC unroll' "$h" || { echo "check_lift_xlate_const: lift_xlate_const scan not unrolled"; n=$((n + 1)); }
	for f in t23/tx_isp_t23_ae_oem.inc t21/tx_isp_t21_adr_oem.inc; do
		grep -A1 '^#define LIFT_XLATE(va) lift_xlate((uint32_t)(va))$' "$D/$f" | grep -qF "$INC" ||
			{ echo "check_lift_xlate_const: $f does not include tx_isp_lift_xlate.h after LIFT_XLATE"; n=$((n + 1)); }
	done
	grep -n '[^_A-Za-z]lift_xlate(T23_' "$D/t23/tx_isp_t23_ae_oem.inc" | grep -q . &&
		{ echo "check_lift_xlate_const: T23 AE named address through lift_xlate()"; n=$((n + 1)); }
	return $n
}
run "$d"; rc=$?
[ $rc = 0 ] || { echo "check_lift_xlate_const: FAIL ($rc)"; exit 1; }
if [ $# = 0 ]; then
	t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
	k=0
	for m in 's/__builtin_constant_p(lift_xv_) ? lift_xlate_const/0 ? lift_xlate_const/:include/tx_isp/tx_isp_lift_xlate.h' \
		 's/^#pragma GCC unroll.*//:include/tx_isp/tx_isp_lift_xlate.h' \
		 '/tx_isp_lift_xlate.h/d:t23/tx_isp_t23_ae_oem.inc' \
		 '/tx_isp_lift_xlate.h/d:t21/tx_isp_t21_adr_oem.inc' \
		 's/LIFT_XLATE(T23_AE_STATIC_FLAGS_VA)/lift_xlate(T23_AE_STATIC_FLAGS_VA)/:t23/tx_isp_t23_ae_oem.inc'; do
		rm -rf "$t/d"; mkdir -p "$t/d/include/tx_isp" "$t/d/t23" "$t/d/t21"
		cp "$d/include/tx_isp/tx_isp_lift_xlate.h" "$t/d/include/tx_isp/"
		cp "$d/t23/tx_isp_t23_ae_oem.inc" "$t/d/t23/"; cp "$d/t21/tx_isp_t21_adr_oem.inc" "$t/d/t21/"
		sed -i "${m%:*}" "$t/d/${m##*:}"
		run "$t/d" >/dev/null && { echo "check_lift_xlate_const: mutant survived: $m"; exit 1; }
		k=$((k + 1))
	done
	echo "check_lift_xlate_const: $k mutants killed"
fi
# host proof: lift_xlate_const == lift_xlate for every address in and around every object of both tables
if command -v cc >/dev/null 2>&1; then
	python3 "$(dirname "$0")/lift_xlate_const_host.py" "$d" || { echo "check_lift_xlate_const: FAIL (host proof)"; exit 1; }
	[ $# = 0 ] && { python3 "$(dirname "$0")/lift_xlate_const_host.py" --mutate | tail -1 | grep -q 'mutant killed' ||
		{ echo "check_lift_xlate_const: FAIL (host proof mutant)"; exit 1; }; }
else echo "check_lift_xlate_const: host proof SKIP (no cc)"; fi
objs() {	# objs <object> <allowed functions> <max call sites>
	python3 - "$@" <<'PY'
import sys
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
o, allow, mx = sys.argv[1], set(x for x in sys.argv[2].split(',') if x), int(sys.argv[3])
e = ELFFile(open(o, 'rb')); sy = e.get_section_by_name('.symtab'); hits = {}
for s in e.iter_sections():
    if not isinstance(s, RelocationSection): continue
    tgt = e.get_section(s['sh_info']).name
    for r in s.iter_relocations():
        x = sy.get_symbol(r['r_info_sym'])
        nm = x.name or (e.get_section(x['st_shndx']).name if isinstance(x['st_shndx'], int) else '')
        if r['r_info_type'] == 5 and nm in ('lift_xlate', '.text.lift_xlate'):    # R_MIPS_HI16 = one call site
            hits[tgt] = hits.get(tgt, 0) + 1
bad = {k: v for k, v in hits.items() if k.replace('.text.', '', 1) not in allow}
tot = sum(hits.values())
print('check_lift_xlate_const: %s: %d lift_xlate call sites %s' % (o.split('/')[-1], tot, sorted(hits.items())))
sys.exit(1 if bad or tot > mx else 0)
PY
}
python3 -c 'import elftools' 2>/dev/null || { echo "check_lift_xlate_const: object checks SKIP (no pyelftools)"; echo "check_lift_xlate_const: PASS"; exit 0; }
if [ -r "${T21_RECOVERED_O:-}" ]; then objs "$T21_RECOVERED_O" "" 0 || exit 1
else echo "check_lift_xlate_const: T21 object SKIP (T21_RECOVERED_O missing)"; fi
if [ -r "${T23_CORE_O:-}" ]; then objs "$T23_CORE_O" "LA_tisp_ae0_get_hist,LA_tisp_ae0_process_impl" "${T23_XLATE_MAX:-2}" || exit 1
else echo "check_lift_xlate_const: T23 object SKIP (T23_CORE_O missing)"; fi
if [ "${XLATE_COST:-0}" = 1 ] && [ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_IQ_BIN:-}" ] && [ -r "${T23_CORE_O:-}" ]; then
	python3 "$d/t23/audit/aelift_cost.py" "$T23_OEM_KO" "$T23_CORE_O" "$T23_IQ_BIN" 1.1 | grep -v '^   ' || exit 1
fi
echo "check_lift_xlate_const: PASS"
