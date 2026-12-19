#!/bin/sh
# check_t41_dn_refresh_1364.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1364)
# The day/night bank switch must run the vendor TOP/CCM/CLM/BCSH dn refresh (vendor tx-isp-t41.ko 4bf4e6fb:
# tisp_top_dn_params_refresh 0x21c50 memcpy(st_top_cfg + ch * 0x21, tparamsP[ch] + 4, 0x20);
# tisp_ccm_dn_params_refresh 0x65fb0 interp_by_ct(info+144, force 1) / interp_by_ev(info+136);
# tisp_clm_dn_params_refresh 0x64fa4 csc get + csc para + ct_interp(info+96, force 1) + LUT;
# tisp_bcsh_dn_params_refresh 0x5e0a4 interp_by_ev(info+320) / interp_by_ct(info+312), force 1),
# called from the bank worker in the stock order ccm, clm, bcsh.  They were return-0 stubs before.
# Also: tisp_ccm/bcsh_wdr_en (0x65f18 / 0x5e00c, same bodies) delegate to them; tisp_s_wdr_en uses the live
# defog (t41_dfg_wdr_en); the AE + defog part of the event (api_ae_dn_par_refresh, tisp_defog_dn_params_refresh)
# runs in the AE frame worker (t41_vae_dn_poll); tisp_ae_set_hardware_param divides signed like 0x2214c.
# 1. source guard (--mutate: a wrong CT offset / a dropped call must fail);
# 2. TOP and AE hardware-param binary oracles vs the vendor module when T41_OEM_KO and the built tx_isp_t41_recovered.o exist, else SKIP.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(fn "$1" 'int32_t tisp_ccm_dn_params_refresh(uint32_t channel)')
	echo "$b" | grep -q 'info + 144' && echo "$b" | grep -q 'info + 136' && echo "$b" | grep -q 't41_ccm_update(ct, ev, 1)' ||
		{ echo "check_t41_dn_refresh_1364: ccm dn refresh not last CT(+144)/EV(+136) forced"; return 1; }
	b=$(fn "$1" 'int32_t tisp_bcsh_dn_params_refresh(uint32_t channel, uint32_t dn_mode)')
	echo "$b" | grep -q 'info->ct' && echo "$b" | grep -q 'info->ev' && echo "$b" | grep -q 't41_bcsh_update(ct, ev, 1)' ||
		{ echo "check_t41_dn_refresh_1364: bcsh dn refresh not last CT/EV forced"; return 1; }
	b=$(fn "$1" 'int32_t tisp_clm_dn_params_refresh(uint32_t unused)')
	echo "$b" | grep -q 't41_clm_vendor_load(READ_ONCE(\*(const uint32_t \*)(const void \*)(info + 96)), 1)' ||
		{ echo "check_t41_dn_refresh_1364: clm dn refresh not forced at info+96"; return 1; }
	b=$(fn "$1" 'int32_t tisp_top_dn_params_refresh(uint32_t channel)')
	echo "$b" | grep -q 'memcpy(st_top_cfg + channel \* 33, (const void \*)(uintptr_t)(params + 4), 32)' ||
		{ echo "check_t41_dn_refresh_1364: top dn refresh memcpy missing"; return 1; }
	b=$(fn "$1" 'static void t41_dn_bank_workfn(struct work_struct *work)')
	echo "$b" | grep -q 'tisp_top_dn_params_refresh(0)' || { echo "check_t41_dn_refresh_1364: worker skips top"; return 1; }
	o=$(echo "$b" | grep -n 'tisp_ccm_dn_params_refresh(0)\|tisp_clm_dn_params_refresh(0)\|tisp_bcsh_dn_params_refresh(0, mode)' |
		sed 's/.*tisp_\([a-z]*\)_dn.*/\1/' | tr '\n' ' ')
	[ "$o" = "ccm clm bcsh " ] || { echo "check_t41_dn_refresh_1364: worker order '$o' (want ccm clm bcsh)"; return 1; }
	fn "$1" 'int32_t tisp_ccm_wdr_en(uint32_t channel)' | grep -q 'return tisp_ccm_dn_params_refresh(channel);' ||
		{ echo "check_t41_dn_refresh_1364: ccm wdr_en not the dn refresh"; return 1; }
	fn "$1" 'int32_t tisp_bcsh_wdr_en(uint32_t channel, uint32_t enable)' | grep -q 'return tisp_bcsh_dn_params_refresh(channel, enable);' ||
		{ echo "check_t41_dn_refresh_1364: bcsh wdr_en not the dn refresh"; return 1; }
	fn "$1" 'int32_t tisp_s_wdr_en(uint32_t ch, uint32_t en, uint32_t mode)' | grep -q '^	t41_dfg_wdr_en(ch, en);' ||
		{ echo "check_t41_dn_refresh_1364: s_wdr_en skips the live defog"; return 1; }
	b=$(fn "$1" 'static void t41_vae_dn_poll(unsigned char *cache)')
	echo "$b" | grep -q 'tisp_ae_set_hardware_param(0);' && echo "$b" | grep -q 'vae_tisp_ae_clac_deflicker_cfg(0,' &&
		echo "$b" | grep -q 'cache\[1281\] = 1;' && echo "$b" | grep -q 't41_dfg_dn_params_refresh(0, p & 1, par\[0\], par\[1\]);' ||
		{ echo "check_t41_dn_refresh_1364: AE/defog dn part missing"; return 1; }
	grep -q 'WRITE_ONCE(t41_dn_frame_pending, BIT(31) | mode);' "$1" && grep -q '^static int t41_dn_bank = 0x3fffff;' "$1" ||
		{ echo "check_t41_dn_refresh_1364: bank worker does not hand the AE/defog part over"; return 1; }
	fn "$1" 'int64_t tisp_ae_set_hardware_param(uint32_t channel)' | grep -q '(int32_t)horizontal_offset) /' ||
		{ echo "check_t41_dn_refresh_1364: AE grid step not signed"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/ct = READ_ONCE(\*(const uint32_t \*)(const void \*)(info + 144));/ct = READ_ONCE(*(const uint32_t *)(const void *)(info + 136));/' \
		's/T41_DN_STEP(8, tisp_clm_dn_params_refresh(0));//' \
		's/\(t41_clm_vendor_load(READ_ONCE(.*(info + 96))\), 1);/\1, 0);/' \
		's/r = tisp_top_dn_params_refresh(0);/r = 0;/' \
		's/return tisp_ccm_dn_params_refresh(channel);/return 0;/' \
		's/^	t41_dfg_wdr_en(ch, en);/	tisp_defog_wdr_en(ch, en);/' \
		's/	cache\[1281\] = 1;/	(void)cache;/' \
		's/^static int t41_dn_bank = 0x3fffff;/static int t41_dn_bank = 0x2fffff;/'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		cmp -s "$f" "$tmp/tx_isp_t41_recovered.c" && { echo "check_t41_dn_refresh_1364: mutation did not apply: $m"; rm -rf "$tmp"; exit 1; }
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_dn_refresh_1364: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
o=${T41_RECOVERED_O:-$d/tx_isp_t41_recovered.o}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	for sp in tisp_top_dn_params_refresh tisp_ae_set_hardware_param; do
		python3 "$(dirname "$0")/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$(dirname "$0")/t41/oracle_specs_1364/$sp.spec" --n 1000 | tail -1 | grep -q ', 0 mismatches' || { echo "check_t41_dn_refresh_1364: oracle mismatch $sp"; exit 1; }
	done
	echo "check_t41_dn_refresh_1364: ok (source + TOP/AE-hw oracles)"
else
	echo "check_t41_dn_refresh_1364: ok (source; oracle SKIP: set T41_OEM_KO and build driver/t41)"
fi
