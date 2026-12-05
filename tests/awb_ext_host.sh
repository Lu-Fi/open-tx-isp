#!/bin/sh
# AWB study 2026-12-02 (#1133, A' / B / C): build + run tests/awb_ext_host.c (shared leaves vs the T41 / T32 ports, tiziano-1
# adapter switch-off byte identity and restore), then mutations that must be caught.  With T23_OEM_KO (vendor tx-isp-t23.ko)
# and python3 unicorn + pyelftools also the B leaf against the vendor T23 JZ_Isp_Awb table step (tools/ko_emu/
# oracle_t23_awb_prior.py) and the #1136 per-zone CT prior against the vendor Tiziano_Awb_Ct_Detect (oracle_t23_awb_ctdet.py,
# T23_BINS = optional IQ bins), else that part is SKIPped (error with T40_ORACLE_STRICT=1).
cd "$(dirname "$0")" || exit 2
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 = driver root, $2 = tag
	mkdir -p "$W/$2/tests/t32_oracle" && cp awb_ext_host.c "$W/$2/tests/t32_oracle/" && cp t32_oracle/t32_oracle_env.h "$W/$2/tests/t32_oracle/" \
		&& ln -sfn "$1" "$W/$2/driver" || return 2
	$CC -O1 -Wall -Wextra -Werror -I "$W/$2/driver/t32" "$W/$2/tests/t32_oracle/awb_ext_host.c" -o "$W/$2/t" || return 2
	"$W/$2/t" > "$W/$2/out" 2>&1
}
run "$(pwd)/../driver" real; rc=$?; cat "$W/real/out"
[ $rc = 0 ] || { echo "awb_ext_host: FAIL (rc=$rc)"; exit 1; }
mut() {  # $1 = name, $2 = file below driver/, $3 = sed expression
	mkdir -p "$W/m$1" && cp -a ../driver/common ../driver/t23 ../driver/t31 ../driver/t32 ../driver/t41 ../driver/include "$W/m$1/" 2>/dev/null
	sed -i "$3" "$W/m$1/$2"
	cmp -s "../driver/$2" "$W/m$1/$2" && { echo "awb_ext_host: mutation $1 did not apply"; return 1; }
	run "$W/m$1" "r$1"; r=$?
	[ $r = 0 ] && { echo "awb_ext_host: mutation $1 NOT detected"; return 1; }
	echo "awb_ext_host: mutation $1 detected"
}
fail=0
mut span common/tx_isp_awb_prior.h 's/th_lo\[i\], u - m0, st)/th_lo[i], u - m0 + 1, st)/' || fail=1
mut meshspan common/tx_isp_awb_prior.h 's/^\tif (u < m1 + st) {/\tif (u <= m1 + st) {/' || fail=1
mut satmax common/tx_isp_awb_satw.h 's/		d = p < q ? q : p;/		d = p < q ? p : q;/' || fail=1
mut holdrec common/tx_isp_awb_hold.h 's/			h->valid = 1;/			h->valid = 0;/' || fail=1
mut restore common/tx_isp_awb_t1x.h 's/			s->para_dst\[1\] = s->para_old\[1\];//' || fail=1
mut offwrite common/tx_isp_awb_t1x.h 's/	if ((!b \&\& !c) || !t)/	if (!t)/; s/	if (b == 1 \&\& tx_isp_awb_t1x_blend/	if (b != 2 \&\& tx_isp_awb_t1x_blend/' || fail=1
[ $fail = 0 ] || { echo "awb_ext_host: FAIL (mutation)"; exit 1; }
if [ -r "${T23_OEM_KO:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 ../tools/ko_emu/oracle_t23_awb_prior.py "$T23_OEM_KO" "$W/real/t" --n 3000 | tail -3 || { echo "awb_ext_host: FAIL (T23 vendor prior oracle)"; exit 1; }
	# #1136: per-zone CT prior vs the vendor Tiziano_Awb_Ct_Detect (T23_BINS = optional T23 IQ bins for real tables)
	python3 ../tools/ko_emu/oracle_t23_awb_ctdet.py "$T23_OEM_KO" "$W/real/t" ${T23_BINS:-} --n 40 | tail -3 || { echo "awb_ext_host: FAIL (T23 vendor Ct_Detect prior oracle)"; exit 1; }
	mut ctslope common/tx_isp_awb_prior.h 's/\t\t\tslope = hi;/\t\t\tslope = hi + 1;/' >/dev/null 2>&1
	[ -x "$W/rctslope/t" ] || { echo "awb_ext_host: FAIL (ctslope mutation not built)"; exit 1; }
	python3 ../tools/ko_emu/oracle_t23_awb_ctdet.py "$T23_OEM_KO" "$W/rctslope/t" --n 15 >/dev/null 2>&1 \
		&& { echo "awb_ext_host: FAIL (Ct_Detect oracle missed the slope mutation)"; exit 1; }
	echo "awb_ext_host: Ct_Detect oracle mutation ctslope detected"
else
	echo "awb_ext_host: T23 vendor prior oracle SKIP (set T23_OEM_KO, python3 unicorn + pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
fi
echo "awb_ext_host: PASS"
