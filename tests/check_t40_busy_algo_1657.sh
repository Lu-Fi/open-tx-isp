#!/bin/sh
# check_t40_busy_algo_1657.sh [--mutate]   (openimp #1657)
# Executed proofs for T40 functions the readable-driver chain changed without one (tools/ko_emu/oracle_t40_busy_algo_1657.py):
# update_isp_osd, tisp_s_mscaler_mask_attr and ispcore_irq_sec_fd_work against the stock tx-isp-t40.ko with the shadow DMA
# idle and busy (#1916), tx_isp_ioctl_algo_close and tx_isp_ioctl_awb_algo_open (ours only: #65, #1723) against a model.
# Every lock taken must be released on every path.  --mutate: every single-instruction mutant must fail.
# Needs T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP
# (an error with T40_ORACLE_STRICT=1).  No temporary files.
n=check_t40_busy_algo_1657; mut=0; [ "$1" = "--mutate" ] && mut=999
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_busy_algo_1657.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants $mut 2>&1); rc=$?
echo "$out" | sed "s/^oracle_t40_busy_algo_1657 /$n: /"
ok=$(echo "$out" | grep -c ' cases.*, 0 mismatches; [a-z]* insns run \([0-9]*\)/\1$')
[ $rc = 0 ] && [ "$ok" = 5 ] || { echo "$n: FAIL (rc $rc, $ok of 5 functions equal with full coverage)"; exit 1; }
[ $mut = 0 ] || [ "$(echo "$out" | grep -c ': mutants \([1-9][0-9]*\) of \1 killed; alive: -$')" = 5 ] || { echo "$n: FAIL (mutants)"; exit 1; }
echo "$n: oracle ok (5 functions)"
