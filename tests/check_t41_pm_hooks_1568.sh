#!/bin/sh
# check_t41_pm_hooks_1568.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1568)
# T41 block inits register their PM hooks {get_regsize, suspend, resume} in tpm_cb like the vendor
# (tx-isp-t41.ko 4bf4e6fb tisp_<b>_init tails; tisp_suspend_all / tisp_resume_all walk all 28 entries).
# 1. source: each listed init stores T41_PM_HOOKS(<vendor byte offset>, <block>) and get_regsize adds the vendor
#    register count.  --mutate: each broken variant must fail.
# 2. binary oracle of every hook in tests/t41/oracle_specs_1568 vs the vendor module when T41_OEM_KO and the
#    noinline object T41_RECOVERED_NOINL_O (tests/t41_recovered_o.sh --noinline) exist, else SKIP.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(dirname "$0")
d=${1:-$H/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
# block  tpm_cb byte offset (vendor sw of tisp_<b>_pm_get_regsize)  register count (vendor get_regsize addiu)
HOOKS='af 156 72
bcsh 216 29
ccm 240 8
cdns 180 20
mdns 144 173
sdns 192 102
ydns 168 19
ysp 204 100
clm 228 10'
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	echo "$HOOKS" | while read -r b off n; do
		fn "$1" "int32_t tisp_${b}_init(" | grep -q "T41_PM_HOOKS($off, $b);" ||
			{ echo "check_t41_pm_hooks_1568: tisp_${b}_init does not register the PM hooks at tpm_cb+$off"; exit 1; }
		fn "$1" "int32_t tisp_${b}_pm_get_regsize(" | grep -q "\*regsize += $n;" ||
			{ echo "check_t41_pm_hooks_1568: tisp_${b}_pm_get_regsize does not add $n"; exit 1; }
	done || return 1
	grep -q 'e_\[2\] = (uint32_t)(uintptr_t)tisp_##b##_pm_resume;' "$1" ||
		{ echo "check_t41_pm_hooks_1568: T41_PM_HOOKS layout"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/    T41_PM_HOOKS(228, clm);//' \
		's/    T41_PM_HOOKS(228, clm);/    T41_PM_HOOKS(232, clm);/' \
		'/^int32_t tisp_clm_pm_get_regsize(/,/^}/s/\*regsize += 10;/*regsize += 11;/' \
		's/	e_\[2\] = (uint32_t)(uintptr_t)tisp_##b##_pm_resume;/	e_[2] = 0;/' \
		's/        T41_PM_HOOKS(156, af);//' \
		's/    T41_PM_HOOKS(204, ysp);/    T41_PM_HOOKS(208, ysp);/' \
		'/^int32_t tisp_ysp_pm_get_regsize(/,/^}/s/\*regsize += 100;/*regsize += 99;/' \
		's/    T41_PM_HOOKS(144, mdns);//'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		cmp -s "$f" "$tmp/tx_isp_t41_recovered.c" && { echo "check_t41_pm_hooks_1568: mutation did not apply: $m"; rm -rf "$tmp"; exit 1; }
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_pm_hooks_1568: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
o=${T41_RECOVERED_NOINL_O:-}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -n "$o" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	n=0
	for sp in "$H"/t41/oracle_specs_1568/*.spec; do
		python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$sp" --n "${N:-500}" | tail -1 | grep -q ', 0 mismatches' ||
			{ echo "check_t41_pm_hooks_1568: oracle mismatch $(basename "$sp")"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_pm_hooks_1568: ok (source + mutations + $n hook oracles)"
else
	echo "check_t41_pm_hooks_1568: ok (source; oracle SKIP: set T41_OEM_KO and T41_RECOVERED_NOINL_O)"
fi
