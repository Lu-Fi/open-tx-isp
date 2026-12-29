#!/bin/sh
# t21_adr_start_2605_check.sh [--mutate]   (Lu-Fi/openimp #2605, beyond vendor: ADR over the start of a kept T21 session)
# tisp_adr_process leaves out the first two runs of a session that goes on from the last exposure.  This check proves
# with the stock module (tools/ko_emu/oracle_t21_adr_deep.py --session, every callee runs) that nothing else differs:
#  - the two left-out calls change nothing but their counter: no register write, no word of our .data / .bss;
#  - the third and fourth call are equal to stock tisp_adr_process (0x275c8): objects, register writes, order;
#  - t21_adr_regs repeats exactly the 163 register writes of the last stock run.
# Who sets and clears the counter: tests/t21_ae_session_2533.py.
# --mutate: driver mutants are BUILT (tests/t21_rev1224_obj.sh) and must fail the same run.
# Inputs: T21_OEM_KO, T21_RECOVERED_O, jxf23.bin of the ingenic-sdk submodule (or T21_ADR_IQ_BIN), unicorn; else SKIP.
N=t21_adr_start_2605_check
H=$(cd "$(dirname "$0")" && pwd); D=$H/../driver; ORA=$H/../tools/ko_emu/oracle_t21_adr_deep.py
BIN=${T21_ADR_IQ_BIN:-$H/../external/ingenic-sdk/sensor-iq/t21/jxf23.bin}
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "$BIN" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / jxf23.bin (ingenic-sdk submodule) / unicorn missing)"; exit 0
fi
W=$(mktemp -d "${TMPDIR:-/tmp}/t21adr.XXXXXX"); trap 'rm -rf "$W"' EXIT
run() {	# <object> <log>: at least 4 compared states, 0 mismatches
	MIN_COMPARED=4 timeout 900 python3 "$ORA" "$T21_OEM_KO" "$1" tisp_adr_process --n 12 --seed 1482 --bin "$BIN" --session --scene --show 2 > "$2" 2>&1
}
if [ "${1:-}" != "--mutate" ]; then
	[ -r "${T21_RECOVERED_O:-}" ] || { echo "$N: SKIP (T21_RECOVERED_O missing)"; exit 0; }
	run "$T21_RECOVERED_O" "$W/log" || { tail -5 "$W/log" | cut -c1-400; echo "$N: FAILED"; exit 1; }
	tail -2 "$W/log" | cut -c1-300; echo "$N: ok"; exit 0
fi
M=$W/tree; mkdir -p "$M"; cp -r "$D" "$M/driver"; [ -d "$H/../include" ] && cp -r "$H/../include" "$M/include"
sh "$H/t21_rev1224_obj.sh" "$M" "$W/base.o" > "$W/build.log" 2>&1; rc=$?
[ $rc = 3 ] && { echo "$N --mutate: SKIP (no T21 compile recipe)"; exit 0; }
[ $rc = 0 ] || { tail -3 "$W/build.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
run "$W/base.o" "$W/log" || { tail -5 "$W/log" | cut -c1-400; echo "$N --mutate: FAILED (unmodified code)"; exit 1; }
k=0; t=0
mu() {	# <label> <file> <sed script>
	t=$((t + 1)); cp "$D/t21/$2" "$M/driver/t21/$2"; sed -i "$3" "$M/driver/t21/$2"
	if cmp -s "$D/t21/$2" "$M/driver/t21/$2"; then echo "$N: mutation $1 did not apply"; return; fi
	if ! sh "$H/t21_rev1224_obj.sh" "$M" "$W/m.o" > "$W/build.log" 2>&1; then echo "$N: mutation $1 does not build"
	elif run "$W/m.o" "$W/mlog"; then echo "$N: mutation $1 survived"
	elif grep -qE '^case .*(session:|first diff)' "$W/mlog"; then k=$((k + 1)); echo "$N: mutation $1 killed"
	else echo "$N: mutation $1: the oracle failed for another reason"; tail -2 "$W/mlog" | cut -c1-300; fi
	cp "$D/t21/$2" "$M/driver/t21/$2"
}
R=tx_isp_t21_recovered.c; I=tx_isp_t21_adr_oem.inc
P='/^int32_t tisp_adr_process(void)$/,/^}/'; G='/^static void t21_adr_regs(void)$/,/^}/'
mu never_left_out $R "$P{s/if (t21_adr_skip)/if (t21_adr_skip > 2)/}"
mu no_count_down $R "$P{/t21_adr_skip--;/d}"
mu always_left_out $R "$P{s/if (t21_adr_skip)/if (t21_adr_skip || 1)/;s/t21_adr_skip--;/t21_adr_skip -= !!t21_adr_skip;/}"
mu left_out_writes $R "$P{s/^		t21_adr_skip--;/&\n		t21_adr_regs();/}"
mu left_out_changes_state $R "$P{s/^		t21_adr_skip--;/&\n		((u32 *)(void *)adr_hist)[0]++;/}"
mu map_curve_missing $I "$G{s/i < 20; i++/i < 19; i++/}"
mu ct_order $I "$G{s/ct\[2\] << 16 | ct\[1\] << 8/ct[1] << 16 | ct[2] << 8/}"
echo "$N --mutate: $k/$t mutations killed"
[ $k = $t ]
