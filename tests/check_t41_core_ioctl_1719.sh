#!/bin/sh
# check_t41_core_ioctl_1719.sh [--mutate]   (openimp #1719, #539; cross-SoC check of #1706)
# T41 ispcore_core_ops_ioctl vs stock tx-isp-t41.ko 0x73f48: the frame-done event 0x0100000b drops the result of
# tx_isp_send_event_to_remote like stock (0x740cc jalr with move s0,zero) and always goes on to the child widgets.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_core_ioctl_539r.py (all events, child fan-out) and
# oracle_t41_vic_ioctl_539r.py (vic_core_ops_ioctl, stock 0x2fa4: equal as it is).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int32_t ispcore_core_ops_ioctl\(uintptr_t sd_addr, uint32_t cmd_code, uintptr_t arg_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_core_ioctl_1719: ispcore_core_ops_ioctl not found"; return 1; }
	grep -q 'tx_isp_send_event_to_remote(' "$T/fn.c" || { echo "check_t41_core_ioctl_1719: the frame-done event is not sent"; return 1; }
	if grep -qE '(=|return|if \()[ (]*tx_isp_send_event_to_remote\(' "$T/fn.c"; then
		echo "check_t41_core_ioctl_1719: the result of the frame-done event is used (stock 0x740cc drops it)"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	sed 's/^\t\t\ttx_isp_send_event_to_remote($/\t\t\tret = tx_isp_send_event_to_remote(/' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_core_ioctl_1719: mutant did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_core_ioctl_1719: mutant survived"; exit 1; }
	echo "check_t41_core_ioctl_1719: 1/1 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_core_ioctl_1719: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_core_ioctl_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "check_t41_core_ioctl_1719: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6; do
		python3 "$K/oracle_t41_core_ioctl_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_core_ioctl_1719: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_core_ioctl_1719: oracle ok ($out)"
# openimp #539: vic_core_ops_ioctl (stock 0x2fa4) equals ours as it is; kept by the same kind of oracle
out=$(python3 "$K/oracle_t41_vic_ioctl_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "check_t41_core_ioctl_1719: vic oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5; do
		python3 "$K/oracle_t41_vic_ioctl_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_core_ioctl_1719: vic oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_core_ioctl_1719: vic oracle ok ($out)"
