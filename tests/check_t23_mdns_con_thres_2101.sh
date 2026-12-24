#!/bin/sh
# check_t23_mdns_con_thres_2101.sh [--mutate]   (Lu-Fi/openimp#2101)
# T23 MDNS reg 0x7a00 = mdns_y_con_stren_intp << 8 | mdns_y_con_thres_intp like stock tisp_mdns_y_2d_param_cfg
# (tx-isp-t23.ko md5 8237acb1, 0x57364; 0x577f0-0x57804: isp_memopt == 1 clears the threshold first, 0x57808-0x57820:
# the write).  Our live writer regtrace_t23_mdns_y_2d_param_cfg (driver/t23/tx_isp_t23_mdns_writers.inc) wrote the
# strength only, so the low byte (luma contrast threshold) was always 0 with isp_memopt != 1.
# Binary oracle: tools/ko_emu/t33_binoracle.py with tools/ko_emu/hand_t23/mdns_y_2d_param_cfg_2101.spec (every
# register write of the whole function, all 48 interpolated inputs, isp_memopt 0/1/2) on THIS tree's object.
# --mutate: the unchanged tree must pass first; then every mutation is BUILT (tests/t23_core_o.sh, the mutated .inc
# next to a copy of tx_isp_t23_core.c) and must make the oracle report mismatches.  The first one is the old defect.
# Inputs: T23_OEM_KO, T23_KBUILD_CMD, python3 with unicorn + pyelftools; without them SKIP (source guard only).
N=check_t23_mdns_con_thres_2101
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/t33_binoracle.py
SPEC=$R/tools/ko_emu/hand_t23/mdns_y_2d_param_cfg_2101.spec
D=$R/driver/t23; I=$D/tx_isp_t23_mdns_writers.inc; KO=${T23_OEM_KO:-}
S='/^static int regtrace_t23_mdns_y_2d_param_cfg(void)$/,/^}/'
B=$(awk '/^static int regtrace_t23_mdns_y_2d_param_cfg\(void\)$/,/^}/' "$I")
echo "$B" | grep -qF 'system_reg_write(0x7a00, mdns_y_con_stren_intp << 8 | mdns_y_con_thres_intp);' &&
	echo "$B" | grep -qF 'if (t23_isp_memopt == 1)' ||
	{ echo "$N: FAILED (regtrace_t23_mdns_y_2d_param_cfg: 0x7a00 is not stren << 8 | thres with the memopt clear)"; exit 1; }
if [ ! -r "$KO" ] || [ ! -r "${T23_KBUILD_CMD:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing; source guard ok)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
( cd "$H" && sh ./t23_core_o.sh "$W/core.o" ) > "$W/b.log" 2>&1 || { tail -5 "$W/b.log"; echo "$N: build failed"; exit 1; }
python3 "$PY" "$KO" "$W/core.o" "$SPEC" --n "${N_MDNS:-300}" > "$W/o.log" 2>&1
grep -q "tisp_mdns_y_2d_param_cfg: [1-9][0-9]* cases, 0 mismatches" "$W/o.log" ||
	{ tail -6 "$W/o.log"; echo "$N: FAILED (differs from the vendor)"; exit 1; }
echo "$N: ok ($(grep 'tisp_mdns_y_2d_param_cfg:' "$W/o.log" | tail -1))"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
mutant1() {	# mutant <label> <sed script on the .inc>
	cp "$D/tx_isp_t23_core.c" "$M/tx_isp_t23_core.c"
	sed "$2" "$I" > "$M/tx_isp_t23_mdns_writers.inc"
	if cmp -s "$M/tx_isp_t23_mdns_writers.inc" "$I"; then echo "$N: mutation $1 did not change the source"; return; fi
	( cd "$H" && sh ./t23_core_o.sh "$M/m.o" "$M/tx_isp_t23_core.c" ) > "$M/mb.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" "$KO" "$M/m.o" "$SPEC" --n 60 > "$M/m.log" 2>&1
	if grep -qE 'tisp_mdns_y_2d_param_cfg: [0-9]+ cases, [1-9][0-9]* mismatches' "$M/m.log"; then
		echo "$N: mutation $1 killed ($(grep 'tisp_mdns_y_2d_param_cfg:' "$M/m.log" | tail -1))"
	else
		echo "$N: mutation $1 survived or broke the oracle"; tail -3 "$M/m.log"
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (own tree copy and object each)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
# old defect: the low byte is lost (the masked read keeps the symbol: a fully unread static is dropped by the compiler)
mutant old_low_byte_lost "${S}s/system_reg_write(0x7a00, mdns_y_con_stren_intp << 8 | mdns_y_con_thres_intp);/system_reg_write(0x7a00, mdns_y_con_stren_intp << 8 | (mdns_y_con_thres_intp \& ~0xffU));/"
mutant no_memopt_clear "${S}s/if (t23_isp_memopt == 1)/if (0)/"
mutant memopt_any "${S}s/if (t23_isp_memopt == 1)/if (t23_isp_memopt)/"
mutant stren_shift "${S}s/system_reg_write(0x7a00, mdns_y_con_stren_intp << 8 |/system_reg_write(0x7a00, mdns_y_con_stren_intp << 9 |/"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
