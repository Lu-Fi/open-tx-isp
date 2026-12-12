#!/bin/sh
# openimp #539 (de-lift worker Z2): the rewritten T21 tisp_ae_process_impl (L_tisp_ae_process_impl in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x2c8e4 on the states of t21_ae_proc_cases.py
# (effect delay 0..8, first exposure frame, gains changed / unchanged, manual AE).  t21_ae_proc_vendor.crc = frozen
# vendor results (tools/ko_emu/oracle_t21_ae_proc.py --freeze, which also proves the compiled MIPS object against
# the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ae_proc_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ae_proc.inc <<'PY'
import sys
s = open(sys.argv[1]).read(); out = []
for f in ("L_tisp_ae_process_impl",):
    d = s.index('static uint64_t %s(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{' % f)
    out.append(s[d:s.index('\n}\n', d) + 3])
m = s.index('#define T21_AE_DELAY_MAX')                    # openimp #1386 clamp bound
out.insert(0, s[m:s.index('\n\n', m) + 1])
open(sys.argv[2], 'w').write("\n".join(out))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_ae_proc_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ae_proc_vendor.crc || { echo "FAIL: T21 tisp_ae_process_impl differs from the vendor ($(diff $T/got.txt t21_ae_proc_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ae_proc: PASS ($(wc -l < t21_ae_proc_vendor.crc) states)"
	# openimp #1386 (beyond vendor, user OK 2026-12-12): effect delay d outside 0..8 stays inside the caches;
	# d > 8 acts like d = 8 (same result text)
	for d in 9 10 14 -1 -7; do
		awk -v d=$d 'NR <= 200 { $2 = d; print }' $T/cases.txt > $T/oob.txt
		$T/h --oob < $T/oob.txt > $T/oob.out 2>&1 || { echo "FAIL: T21 AE cache clamp (#1386), d $d: $(grep -m1 OOB $T/oob.out || echo crash)"; return 1; }
		[ $d -lt 0 ] && continue
		awk 'NR <= 200 { $2 = 8; print }' $T/cases.txt | $T/h > $T/d8.out
		$T/h < $T/oob.txt | cmp -s - $T/d8.out || { echo "FAIL: T21 AE cache clamp (#1386): d $d does not act like d = 8"; return 1; }
	done
	echo "t21_ae_proc: #1386 clamp PASS (d 9 10 14 -1 -7)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q -e 'differs from the vendor' -e 'cache clamp (#1386)' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done <<'EOM'
s/^\ttune\[12\] = T21_VA(ae_stable_tol);/\ttune[12] = T21_VA(_AePointPos);/
s/^\tstk\[32\] = T21_VA(_ae_stat);/\tstk[32] = T21_VA(_scene_para);/
s/^\tfor (k = d; k >= 0; k--) {/\tfor (k = d - 1; k >= 0; k--) {/
s/^\tfor (k = d; k > 0; k--) {/\tfor (k = d; k > 1; k--) {/
s/^\t\tfor (k = 1; k <= d + 1; k++) {/\t\tfor (k = 1; k <= d; k++) {/
s/^\t\tfor (k = 1; k <= d; k++) {/\t\tfor (k = 2; k <= d; k++) {/
s/^\tad_c\[0\] = (uint32_t)L_fix_point_mult2_32(qp, ae_reg\[3\], ae_reg\[1\], 0, 0);/\tad_c[0] = (uint32_t)L_fix_point_mult2_32(qp, ae_reg[1], ae_reg[3], 0, 0);/
s/L_JZ_Isp_Ae_Dg2reg(qp, T21_VA(dg_reg), dg_c\[\*frame\], T21_VA(unity), 0);/L_JZ_Isp_Ae_Dg2reg(qp, T21_VA(dg_reg), dg_c[0], T21_VA(unity), 0);/
s/^\tev\[4\] = ev_c\[\*frame + 1\];/\tev[4] = ev_c[*frame];/
s/^\tif (total_gain_old != x || ctrls\[0\] != 0) {/\tif (total_gain_old != x) {/
s/^\tif (again_old != x || ctrls\[0\] != 0) {/\tif (again_old != x \&\& ctrls[0] != 0) {/
s/^\t\tev\[2\] = 5;/\t\tev[2] = 4;/
s/^\tctrls\[9\] = ev\[4\];/\tctrls[8] = ev[4];/
s/^\t\*count = raw_d < 0 ? (uint32_t)raw_d : 0;/\t*count = (uint32_t)raw_d;/
s/raw_d > T21_AE_DELAY_MAX ? T21_AE_DELAY_MAX : raw_d;/raw_d;/
s/d = raw_d < 0 ? 0 : raw_d >/d = raw_d >/
s/^\tsizeof(oem_ev_cache) \/ 4 - 2 : sizeof(oem_ag_cache) \/ 4 - 1))/\tsizeof(oem_ev_cache) \/ 4 - 2 : sizeof(oem_ag_cache) \/ 4))/
EOM
	echo "t21_ae_proc: $n/$n mutations killed"
else
	check $SRC
fi
