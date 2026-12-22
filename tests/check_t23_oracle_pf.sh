#!/bin/sh
# check_t23_oracle_pf.sh [--mutate] [driver/t23]   (openimp #539, proof round pf-t23 2026-12-22)
#
# Binary oracle (Unicorn, tools/ko_emu/t33_binoracle.py) of readable T23 functions that had no proof yet, vs the
# stock tx-isp-t23.ko (T23_OEM_KO) and tx_isp_t23_core.o of this tree (T23_CORE_O, or built from T23_KBUILD_CMD):
#   tiziano_dmsc_dn_params_refresh 0x564a4 (our early return on a failed refresh is unreachable: the stock and
#     our bank copy return 0), tiziano_dpc_dn_params_refresh 0x298a4, tiziano_ydns_dn_params_refresh 0x29f38
#     (gain_old += 0x200 forces the register refresh), tiziano_sdns_dn_params_refresh 0x416e8,
#     tiziano_clm_dn_params_refresh 0x3b2c4, private_i2c_transfer 0x9ee4, private_capable 0x9fb4 (stock: through
#     the pfaces kernel table; ours: the kernel import), video_input_cmd_open 0x40e0 (seq file of 0x200 bytes).  Callee returns are 0 where the real callee always
#     returns 0 (GCC turns 'f(); return 0;' into a tail call then).
# Specs: tests/t23_oracle_pf/*.spec (all vendor instructions run; the functions have no branches).
# --mutate: object mutants (source edit -> tx_isp_t23_core.o -> oracle of that spec) must show a mismatch.
# the mutant run takes ~15 min: run from a copy, sh reads its script incrementally (an edit mid-run broke a run)
if [ -z "${CPF_H:-}" ]; then
	CPF_H=$(cd "$(dirname "$0")" && pwd); export CPF_H; c=$(mktemp); cp "$0" "$c"
	sh "$c" "$@"; r=$?; rm -f "$c"; exit $r
fi
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$CPF_H
d=${1:-$H/../driver/t23}
f=$d/tx_isp_t23_core.c
nm=check_t23_oracle_pf
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
if [ -z "${T23_CORE_O:-}" ] && [ -r "${T23_KBUILD_CMD:-}" ] && [ -r "${T23_OEM_KO:-}" ]; then
	sh "$H/t23_core_o.sh" "$W/core.o" "$f" > /dev/null 2>&1 && T23_CORE_O=$W/core.o
fi
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$nm: oracle SKIP (T23_OEM_KO / T23_CORE_O = tx_isp_t23_core.o / python3 unicorn+pyelftools missing)"
	exit 0
fi
orc() {  # $1 = object, $2 = spec; prints the summary line
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$1" "$2" --n "${N:-300}" 2>&1 | tail -1
}
rc=0
for s in "$H"/t23_oracle_pf/*.spec; do
	out=$(orc "$T23_CORE_O" "$s")
	echo "$out" | grep -q ' 0 mismatches$' || { echo "$nm: oracle FAIL $(basename "$s"): $out"; rc=1; }
done
[ $rc = 0 ] || exit 1
echo "$nm: oracle ok (vendor == ours, $(ls "$H"/t23_oracle_pf/*.spec | wc -l) specs)"
[ $mut = 1 ] || exit 0
[ -r "${T23_KBUILD_CMD:-}" ] || { echo "$nm: mutants SKIP (T23_KBUILD_CMD unset)"; exit 0; }
m=0; n=0
mutant() {  # $1 = spec name, $2 = sed script (must change the source)
	n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
	if cmp -s "$f" "$W/m.c"; then echo "$nm: mutant $n ($1) does not apply"; m=1; return; fi
	sh "$H/t23_core_o.sh" "$W/m.o" "$W/m.c" > /dev/null 2>&1 || { echo "$nm: mutant $n ($1) does not build"; m=1; return; }
	out=$(orc "$W/m.o" "$H/t23_oracle_pf/$1.spec")
	echo "$out" | grep -q ' 0 mismatches$' && { echo "$nm: mutant $n ($1) survived"; m=1; }
}
mutant tiziano_dmsc_dn_params_refresh 's/return tisp_dmsc_all_reg_refresh(regtrace_t23_dmsc_gain_old);/return tisp_dmsc_all_reg_refresh(regtrace_t23_dmsc_gain_old + 1);/'
mutant tiziano_dpc_dn_params_refresh 's/regtrace_t23_dpc_gain_old += 0x200U;/regtrace_t23_dpc_gain_old += 0x100U;/'
mutant tiziano_ydns_dn_params_refresh 's/^    ydns_gain_old += 0x200U;$/    ydns_gain_old += 0x1ffU;/'
mutant tiziano_sdns_dn_params_refresh 's/tisp_sdns_all_reg_refresh(regtrace_t23_source_sdns_gain_old);/tisp_sdns_all_reg_refresh(regtrace_t23_source_mdns_gain_old);/'
mutant tiziano_clm_dn_params_refresh '/^int32_t tiziano_clm_dn_params_refresh(void) {$/,/^}/s/^    tiziano_set_parameter_clm();$/    ;/'
mutant private_i2c_transfer 's/return i2c_transfer(adap, msgs, num);/return i2c_transfer(adap, msgs, num - 1);/'
mutant private_capable 's/return capable(cap);/return !capable(cap);/'
mutant video_input_cmd_open 's/PDE_DATA(inode), 0x200U);/PDE_DATA(inode), 0x100U);/'
[ $m = 0 ] || exit 1
echo "$nm: ok ($n/$n object mutants killed)"
