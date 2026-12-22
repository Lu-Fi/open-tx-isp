#!/bin/sh
# check_t41_pm_hooks_1568.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1568)
# T41 block inits register their PM hooks {get_regsize, suspend, resume} in tpm_cb like the vendor
# (tx-isp-t41.ko 4bf4e6fb tisp_<b>_init tails; tisp_suspend_all / tisp_resume_all walk all 28 entries).
# 1. source: each listed init stores T41_PM_HOOKS(<vendor byte offset>, <block>) and get_regsize adds the vendor
#    register count; the defog chain (tx_isp_t41_dfg_c.inc) stores its three hooks into tpm_cb itself (+120..+128).
#    --mutate: each broken variant must fail.
# 2. binary oracle of every hook in tests/t41/oracle_specs_1568 (incl. the resume callees func_adr_reg_write_every and
#    tisp_lce_write_all_reg) vs the vendor module when T41_OEM_KO and the noinline object T41_RECOVERED_NOINL_O
#    (tests/t41_recovered_o.sh --noinline) exist, else SKIP.  The defog hooks: tools/ko_emu/oracle_t41_dfg_c.py.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(dirname "$0")
d=${1:-$H/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
# block  tpm_cb byte offset (vendor sw of tisp_<b>_pm_get_regsize)  register count (vendor get_regsize addiu)
# [function that registers them, default tisp_<b>_init]
HOOKS='adr 84 361 static int t41_native_adr_init(
lce 132 35 int64_t tisp_lce_init(
af 156 72
bcsh 216 29
ccm 240 8
cdns 180 20
mdns 144 173
sdns 192 102
ydns 168 19
ysp 204 100
clm 228 10'
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
# check DIR: DIR holds tx_isp_t41_recovered.c, tx_isp_t41_adr_runtime.inc, tx_isp_t41_dfg.h, tx_isp_t41_dfg_c.inc
check() {
	all=$(mktemp) || return 2
	cat "$1/tx_isp_t41_recovered.c" "$1/tx_isp_t41_adr_runtime.inc" > "$all"
	echo "$HOOKS" | while read -r b off n init; do
		[ -n "$init" ] || init="int32_t tisp_${b}_init("
		fn "$all" "$init" | grep -q "T41_PM_HOOKS($off, $b);" ||
			{ echo "check_t41_pm_hooks_1568: ${init%(} does not register the $b PM hooks at tpm_cb+$off"; exit 1; }
		fn "$1/tx_isp_t41_recovered.c" "int32_t tisp_${b}_pm_get_regsize(" | grep -q "\*regsize += $n;" ||
			{ echo "check_t41_pm_hooks_1568: tisp_${b}_pm_get_regsize does not add $n"; exit 1; }
	done || { rm -f "$all"; return 1; }
	rm -f "$all"
	grep -q 'e_\[2\] = (uint32_t)(uintptr_t)tisp_##b##_pm_resume;' "$1/tx_isp_t41_recovered.c" ||
		{ echo "check_t41_pm_hooks_1568: T41_PM_HOOKS layout"; return 1; }
	# defog: the table the chain writes is tpm_cb, the three stores sit at words 30..32 (+120..+128)
	grep -q '^#define dfg_tpm_cb ((u32 \*)(void \*)tpm_cb_storage)$' "$1/tx_isp_t41_dfg.h" ||
		{ echo "check_t41_pm_hooks_1568: dfg_tpm_cb is not tpm_cb (defog PM hooks never reach tisp_suspend_all)"; return 1; }
	for w in '30] = t41dfg_ptr(vae_tisp_defog_pm_get_regsize' '31] = t41dfg_ptr(vae_tisp_defog_pm_suspend' '32] = t41dfg_ptr(vae_tisp_defog_pm_resume'; do
		fn "$1/tx_isp_t41_dfg_c.inc" "static s32 t41dfg_init(" | grep -qF "dfg_tpm_cb[$w);" ||
			{ echo "check_t41_pm_hooks_1568: t41dfg_init (tisp_defog_init) does not store dfg_tpm_cb[$w"; return 1; }
	done
	fn "$1/tx_isp_t41_dfg_c.inc" "u64 noinline vae_tisp_defog_pm_get_regsize(" | grep -q '+= 199;' ||
		{ echo "check_t41_pm_hooks_1568: defog get_regsize does not add 199"; return 1; }
	return 0
}
check "$d" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 'recovered.c|s/    T41_PM_HOOKS(228, clm);//' \
		's/    T41_PM_HOOKS(228, clm);/    T41_PM_HOOKS(232, clm);/' \
		'/^int32_t tisp_clm_pm_get_regsize(/,/^}/s/\*regsize += 10;/*regsize += 11;/' \
		's/	e_\[2\] = (uint32_t)(uintptr_t)tisp_##b##_pm_resume;/	e_[2] = 0;/' \
		's/        T41_PM_HOOKS(156, af);//' \
		's/    T41_PM_HOOKS(204, ysp);/    T41_PM_HOOKS(208, ysp);/' \
		'/^int32_t tisp_ysp_pm_get_regsize(/,/^}/s/\*regsize += 100;/*regsize += 99;/' \
		's/    T41_PM_HOOKS(144, mdns);//' \
		'adr_runtime.inc|s/    T41_PM_HOOKS(84, adr);//' \
		'adr_runtime.inc|s/    T41_PM_HOOKS(84, adr);/    T41_PM_HOOKS(88, adr);/' \
		'/^int32_t tisp_adr_pm_get_regsize(/,/^}/s/\*regsize += 361;/*regsize += 360;/' \
		's/    T41_PM_HOOKS(132, lce);//' \
		'/^int32_t tisp_lce_pm_get_regsize(/,/^}/s/\*regsize += 35;/*regsize += 36;/' \
		'dfg.h|s/^#define dfg_tpm_cb ((u32 \*)(void \*)tpm_cb_storage)$/static u32 dfg_tpm_cb[40];/' \
		'dfg_c.inc|s/dfg_tpm_cb\[31\] = t41dfg_ptr(vae_tisp_defog_pm_suspend);/dfg_tpm_cb[33] = t41dfg_ptr(vae_tisp_defog_pm_suspend);/' \
		'dfg_c.inc|/^u64 noinline vae_tisp_defog_pm_get_regsize(/,/^}/s/+= 199;/+= 198;/'; do
		case "$m" in *'|'*) mf=tx_isp_t41_${m%%|*}; m=${m#*|} ;; *) mf=tx_isp_t41_recovered.c ;; esac
		for x in tx_isp_t41_recovered.c tx_isp_t41_adr_runtime.inc tx_isp_t41_dfg.h tx_isp_t41_dfg_c.inc; do cp "$d/$x" "$tmp/$x"; done
		sed "$m" "$d/$mf" > "$tmp/$mf"
		cmp -s "$d/$mf" "$tmp/$mf" && { echo "check_t41_pm_hooks_1568: mutation did not apply: $m"; rm -rf "$tmp"; exit 1; }
		if check "$tmp" >/dev/null; then echo "check_t41_pm_hooks_1568: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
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
