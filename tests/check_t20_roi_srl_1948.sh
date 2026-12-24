#!/bin/sh
# openimp #1948: T10/T20 ae_roi.part.1 / awb_roi.part.2 take the left edge with an unsigned shift like stock
# (tx-isp-t20.ko srl s4,a1,0x18 at 0x187c4 / 0x18a54); the signed shift rejected every ROI whose left edge is
# >= 0x80.  Source guard, and with T20FW_VENDOR_KO + a MIPS compiler + unicorn the binary oracle
# (vdiff fuzz_roi: full u32 ROI words, flips, zone grids; 0 deviations).  --mutate: the signed form must fail
# the source guard (the oracle proof of the old form is in the CHANGELOG entry).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=${T20_FW_SRC:-$d/../driver/t20/tx_isp_t20_firmware.c}
guard() {
	for fn in ae_roi_part_1 awb_roi_part_2; do
		body=$(awk -v fn="$fn" '$0 ~ "^int32_t " fn "\\(void \\*ctx_ptr" {f=1} f{print} f&&/^}/{exit}' "$1")
		[ -n "$body" ] || { echo "FAIL: $fn not found"; return 1; }
		printf '%s\n' "$body" | grep -q 'uint32_t x_start = (uint32_t)roi >> 24;' || { echo "FAIL: $fn: left edge is not an unsigned shift (stock srl, #1948)"; return 1; }
	done
}
guard "$SRC"
if [ "$1" = "--mutate" ]; then
	w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
	sed -e 's/uint32_t x_start = (uint32_t)roi >> 24;/uint32_t x_start = roi >> 24;/' "$SRC" > "$w/m.c"
	if guard "$w/m.c" > /dev/null 2>&1; then echo "FAIL: mutant with the signed shift passes"; exit 1; fi
	echo "check_t20_roi_srl_1948: mutant dies"
fi
if [ -n "$T20FW_VENDOR_KO" ] && [ -f "$T20FW_VENDOR_KO" ]; then
	out=$(${MAKE:-make} --no-print-directory -C "$d/t20_fw" vdiff VDIFF_ARGS="--no-scenario --fuzz 3000 --only ae_roi.part.1,awb_roi.part.2" 2>&1) || { printf '%s\n' "$out" | tail -8; echo "FAIL: vdiff fuzz_roi"; exit 1; }
	if printf '%s\n' "$out" | grep -q 'skipping'; then echo "check_t20_roi_srl_1948: source guard ok, oracle SKIP (no MIPS compiler / unicorn)"; exit 0; fi
	n=$(printf '%s\n' "$out" | grep -c '^same .*_roi\.part\.[12] .*differing=0$' || true)
	[ "$n" = 2 ] || { printf '%s\n' "$out" | tail -8; echo "FAIL: vdiff fuzz_roi: want 2 x same, got $n"; exit 1; }
	echo "check_t20_roi_srl_1948: ok (oracle: ae_roi.part.1, awb_roi.part.2 same)"
else
	echo "check_t20_roi_srl_1948: source guard ok (oracle needs T20FW_VENDOR_KO)"
fi
