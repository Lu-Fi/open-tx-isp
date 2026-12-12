#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 tiziano_ae_params_refresh (L_tiziano_ae_params_refresh in
# driver/t21/tx_isp_t21_adr_oem.inc) copies exactly the vendor's blocks (tx-isp-t21.ko 0x2c398: destination, tparams
# offset, length, in order; the last three only without a pending day/night refresh, then the flag is cleared).
# The table below is read from the vendor disassembly; tools/ko_emu/oracle_t21_ae_refresh.py proves the compiled
# object against the vendor in Unicorn.  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
a = s.index('static noinline uint64_t L_tiziano_ae_params_refresh('); b = s.index('\n}\n', a)
body = s[a:b]
want = """_ae_parameter 26256 152|ae_switch_night_mode 26408 16|_AePointPos 26424 8|_exp_parameter 26432 44|ae_ev_step 26476 20|ae_stable_tol 26496 16|_ev_list 26512 40|_lum_list 26552 24|_at_list 26576 40|_deflicker_para 26616 12|_flicker_t 26628 24|_scene_para 26652 44|ae_scene_mode_th 26696 16|_log2_lut 26712 80|_weight_lut 26792 80|_ae_zone_weight 26872 900|_scene_roui_weight 27772 900|_scene_roi_weight 28672 900|if|_ae_result 29572 16|_ae_stat 29588 20|_ae_wm_q 29608 60|}|clear"""
got = []
for l in body.split('\n'):
    m = re.match(r'\s*T21_AE_BLOCK\((\w+), (\d+), (\d+)\);$', l)
    if m: got.append(' '.join(m.groups()))
    elif re.match(r'\s*if \(ae_dn_refresh_flag == 0\) \{$', l): got.append('if')
    elif re.match(r'\s*\}$', l): got.append('}')
    elif re.match(r'\s*ae_dn_refresh_flag = 0;$', l): got.append('clear')
ok = '|'.join(got) == want and '#define T21_AE_BLOCK(dst, off, len) memcpy((void *)&(dst), tparams + (off), (len))' in s
print('t21_ae_refresh: PASS (21 blocks)' if ok else 'FAIL: T21 tiziano_ae_params_refresh differs from the vendor block table')
sys.exit(0 if ok else 1)
PY
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT
	for m in 's/T21_AE_BLOCK(_ev_list, 26512, 40);/T21_AE_BLOCK(_ev_list, 26512, 36);/' \
		's/T21_AE_BLOCK(_ae_stat, 29588, 20);/T21_AE_BLOCK(_ae_stat, 29592, 20);/' \
		's/\tif (ae_dn_refresh_flag == 0) {/\tif (ae_dn_refresh_flag != 0) {/'; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc >/dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
	done
	echo "t21_ae_refresh: 3/3 mutations killed"
else
	check $SRC
fi
