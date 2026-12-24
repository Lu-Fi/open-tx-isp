#!/bin/sh
# check_t23_dmsc_init_1820.sh [--mutate]   (openimp #1820)
# T23 tiziano_dmsc_init like the stock tx-isp-t23.ko (0x564e4): tiziano_dmsc_params_refresh(), the DMSC gain latch
# (stock: unnamed static .data+0x34930) = 0xffffffff, tisp_dmsc_par_refresh(0x10000, 0x10000, 1).  The automatic oracle
# finds the function equal but books it WEAK: specgen's mutator has no site for U-suffixed literals.
# Source guard on driver/t23/tx_isp_t23_core.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/t33_binoracle.py with the hand spec tools/ko_emu/hand_t23/tiziano_dmsc_init.spec when T23_OEM_KO and
# T23_CORE_O (this tree's tx_isp_t23_core.o) are set, else an oracle SKIP line (an error with T23_ORACLE_STRICT=1).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T23_DIR:-$H/../driver/t23}/tx_isp_t23_core.c
[ -r "$f" ] || { echo "check_t23_dmsc_init_1820: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t tiziano_dmsc_init\(void\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t23_dmsc_init_1820: tiziano_dmsc_init not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t23_dmsc_init_1820: $what"; r=1; }
	done <<'LIST'
1@tuning bank is not refreshed first@tiziano_dmsc_params_refresh();
1@gain latch is not reset to 0xffffffff@    regtrace_t23_dmsc_gain_old = 0xffffffffU;
1@first refresh is not (0x10000, 0x10000, 1)@tisp_dmsc_par_refresh(0x10000U, 0x10000U, 1U);
1@result is not 0 (#1923)@    return 0;
1@the last call may become a tail call again (#1923: the compiler knows the callee returns 0)@    __asm__ volatile("");
0@a callee result is forwarded (#1923)@return tisp_dmsc_par_refresh(
0@a callee result ends the function (#1923)@return ret;
LIST
	[ "$(printf '%s\n' "$body" | grep -n 'tiziano_dmsc_params_refresh();\|regtrace_t23_dmsc_gain_old = \|tisp_dmsc_par_refresh(' | cut -d: -f2- | sed 's/^[^a-z]*//; s/^int ret = //; s/^return //' | cut -c1-22 | paste -sd'|')" = \
	  "tiziano_dmsc_params_re|regtrace_t23_dmsc_gain|tisp_dmsc_par_refresh(" ] || { echo "check_t23_dmsc_init_1820: order is not params refresh, latch, par refresh"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t23_dmsc_init_1820: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t23_dmsc_init_1820: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t23_dmsc_init_1820: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/regtrace_t23_dmsc_gain_old = 0xffffffffU;/regtrace_t23_dmsc_gain_old = 0U;/
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/tisp_dmsc_par_refresh(0x10000U, 0x10000U, 1U);/tisp_dmsc_par_refresh(0x10000U, 0x10000U, 0U);/
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/tisp_dmsc_par_refresh(0x10000U, 0x10000U, 1U);/tisp_dmsc_par_refresh(0x10001U, 0x10000U, 1U);/
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/tiziano_dmsc_params_refresh();/0;/
/^int32_t tiziano_dmsc_init(void)$/,/^}/{/regtrace_t23_dmsc_gain_old = 0xffffffffU;/d}
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/^    return 0;$/    return 1;/
/^int32_t tiziano_dmsc_init(void)$/,/^}/s/^    tisp_dmsc_par_refresh(0x10000U, 0x10000U, 1U);$/    return tisp_dmsc_par_refresh(0x10000U, 0x10000U, 1U);/
MUT
	echo "check_t23_dmsc_init_1820: $k/$k source mutations killed"
fi
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t23_dmsc_init_1820: oracle SKIP (T23_OEM_KO / T23_CORE_O / python3 unicorn+pyelftools)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/../tools/ko_emu/hand_t23/tiziano_dmsc_init.spec" --n "${N:-300}" 2>&1)
case "$out" in *"tiziano_dmsc_init: "[1-9]*" cases, 0 mismatches"*) ;; *) echo "$out" | tail -4; echo "check_t23_dmsc_init_1820: oracle FAIL"; exit 1;; esac
echo "check_t23_dmsc_init_1820: oracle ok (tiziano_dmsc_init, stock == ours: callee order + arguments, gain latch, result)"
