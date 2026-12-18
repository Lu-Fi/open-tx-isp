#!/bin/sh
# check_t41_core_1459.sh [--mutate]   (openimp #1459)
# T41 ispcore_frame_channel_freebufs / ispcore_clks_ops / tisp_msca_addr_fifo_write / tx_isp_vin_remove vs stock
# tx-isp-t41.ko a7149dfe (0x70578 / 0x710ec / 0x63074 / 0xac).  freebufs compares the output index signed like stock
# (0x705bc slti).  Kept as intended (oracle triage): NULL / non-kernel pointer guards, the clka clamp, the freebufs
# FIFO-clear knob (default 0, driver/t41/README.md), the MSCA FIFO trace and live-rearm knob (default off).
# Source guard; oracle (T41_OEM_KO + T41_RECOVERED_O + python3 unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t41_core_1459.py (KSEG0 pointers) and t33_binoracle specs for the FIFO write and vin_remove.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int ispcore_frame_channel_freebufs\(struct t41_core_pad \*pad\) \{$/{p=1} p{print} p&&/^}/{exit}' "$1" |
		grep -q 'if ((int32_t)channel->output_index < 3 &&' || { echo "check_t41_core_1459: freebufs output index compare is not signed (stock slti)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	sed 's/if ((int32_t)channel->output_index < 3 \&\&/if (channel->output_index < 3 \&\&/' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_core_1459: mutant did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_core_1459: mutant survived"; exit 1; }
	echo "check_t41_core_1459: 1/1 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_core_1459: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
python3 "$K/oracle_t41_core_1459.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-400}" | tail -1 | grep -q ' 0 mismatches$' ||
	{ echo "check_t41_core_1459: oracle FAIL freebufs / clks_ops"; exit 1; }
printf '%s\n' "tisp_msca_addr_fifo_write tisp_msca_addr_fifo_write v0 r:0:2 u32 u32" "CALLS system_reg_write:2" "KEEPV1" \
	"GLOBAL ispcore_sd ispcore_sd 4" "ONOP t41_note" "NOP system_reg_read" > "$T/fifo.spec"
printf '%s\n' "tx_isp_vin_remove tx_isp_vin_remove v0 pbuf:512" \
	"# RUN-VENDOR private_kfree private_platform_get_drvdata private_platform_set_drvdata" \
	"CALLS tx_isp_subdev_deinit:1 kfree:1" "KEEPV1" > "$T/vin.spec"
for s in fifo vin; do
	out=$(python3 "$K/t33_binoracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" "$T/$s.spec" --n "${N:-300}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_core_1459: oracle FAIL $s: $out"; exit 1; }
done
echo "check_t41_core_1459: oracle ok (freebufs, clks_ops, msca FIFO write, vin_remove: vendor == ours)"
