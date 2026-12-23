#!/bin/sh
# check_t41_raw_row_1385.sh [--mutate] [driver/t41]   (openimp #1385)
#
# T41 RAW row control (IMP_ISP_RAW_RowControl, tuning control 0x80000a9):
#  - isp_core_tunning_unlocked_ioctl routes 0x80000a9 to t41_tuning_raw_row,
#  - tisp_s_raw_row_control builds the stock block {mode, par[0], par[1],
#    par[30], RDMA, WDMA} with fmt 0 -> 32, tisp_raw_set_row_control runs the
#    stock state machine; host run of both on fixed cases (below), full
#    stock-vs-ours run: tools/ko_emu/oracle_t41_raw_row_1385.py (here with
#    T41_OEM_KO + a python with unicorn in T41_UC_PY).
# --mutate: a dropped default, a lost register write or a wrong rpars flag must fail.
# Exit 0 = ok, 1 = violation.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}; t=$(dirname "$0")
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {  # $1 = recovered.c
	awk '/^int64_t isp_core_tunning_unlocked_ioctl\(/,/^}/' "$1" | grep -q 'request.id == T41_TUNING_RAW_ROW_CONTROL' ||
		{ echo "check_t41_raw_row_1385: 0x80000a9 not routed"; return 1; }
	grep -q '^#define T41_TUNING_RAW_ROW_CONTROL 0x080000a9U$' "$1" || { echo "check_t41_raw_row_1385: control id"; return 1; }
	a=$(fn "$1" 'int64_t tisp_raw_set_row_control(uint32_t channel, uintptr_t ctrl_addr)')
	b=$(fn "$1" 'int32_t tisp_s_raw_row_control(uint32_t channel, uintptr_t request)')
	[ -n "$a" ] && [ -n "$b" ] || { echo "check_t41_raw_row_1385: functions not found"; return 1; }
	printf '%s\n\n%s\n' "$a" "$b" > "$W/raw_row.inc"
	${CC:-cc} -O1 -Wall -Werror -Wno-unused-function -no-pie -fno-pie -I"$W" -o "$W/h" "$t/t41_raw_row/raw_row_host.c" || return 1
	# channel rp1 rp2 rp3 par0 par1 par30 req0..8 -> expected log (stock semantics)
	got=$(printf '%s\n' \
		'0 0 0 0 1920 1080 0 1 4096 1 0 0 0 0 0 0' \
		'0 1 1 0 1920 1080 1 0 0 0 0 0 0 0 0 0' \
		'0 0 0 0 1920 1080 0 1 0 0 0 0 8192 1 1 0' \
		'0 1 0 0 1920 1080 0 1 0 1 0 0 0 0 0 0' \
		'0 0 0 1 1920 1080 0 1 0 0 0 0 8192 1 1 7' | "$W/h" | tr '\n' ';')
	want='D 0x780 0x438 0 0x1000 0x1 0 0x20 0 0 0 0x20;C 16;R 0 1 1 0;C 16;S 100;W 0x21024 0;W 0x801a8 0x4404;W 0x801a8 0x4410;R 0 0 0 0;I 0x780 0x438 0 0 0 0 0x20 0x2000 0x1 0x1 0x20;R 0 1 0 1;R 0xffffffff 1 0 0;P;R 0xffffffff 0 0 1;'
	[ "$got" = "$want" ] || { echo "check_t41_raw_row_1385: host run"; echo " got  $got"; echo " want $want"; return 1; }
	return 0
}
run "$f" || exit 1
# the oracle runs on the unmutated build: the mutant runs below rebuild $W/h
[ -n "${T41_UC_PY:-}" ] || { python3 -c 'import unicorn, elftools' 2>/dev/null && T41_UC_PY=python3; }   # #1831: no silent oracle part
if [ -n "$T41_OEM_KO" ] && [ -n "$T41_UC_PY" ]; then
	"$T41_UC_PY" "$t/../tools/ko_emu/oracle_t41_raw_row_1385.py" "$T41_OEM_KO" "$W/h" || exit 1
else echo "check_t41_raw_row_1385: oracle SKIP (set T41_OEM_KO and a python3 with unicorn + pyelftools)"
fi
if [ $mut -eq 1 ]; then
	for m in 's/ctrl\[7\] = 32;/ctrl[7] = 0;/' 's/system_reg_write(0x801a8, 0x4404);//' 's/T41_RAW_RP(2) = 1;/T41_RAW_RP(2) = 0;/' \
		's/ctrl\[3\] = par\[30\];/ctrl[3] = par[29];/'; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "check_t41_raw_row_1385: mutant did not apply: $m"; exit 1; }
		run "$W/m.c" >/dev/null 2>&1 && { echo "check_t41_raw_row_1385: mutant survived: $m"; exit 1; }
	done
	echo "check_t41_raw_row_1385: 4 mutants killed"
fi
echo "check_t41_raw_row_1385: ok"
