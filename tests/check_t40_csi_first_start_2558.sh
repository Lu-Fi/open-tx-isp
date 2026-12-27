#!/bin/sh
# check_t40_csi_first_start_2558.sh [--mutate]: openimp #2558, the first T40 stream after a restart sets the CSI
# interface type (CSI +0x0c).  Source part: the direct stream path counts the open streams in +0x27c / +0x280 only (stock
# csi_phy_start 0x8a04 / 0x8940); +0x264 is 1 after the probe (stock 0x83d4), so it must never gate the first start.
# Oracle part: tools/ko_emu/oracle_t40_csi_first_start_2558.py, probe -> start -> stop -> start on one device block, stock
# vs ours.  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools.
H=$(cd "$(dirname "$0")" && pwd); f=$H/../driver/t40/tx_isp_t40_recovered.c; N=check_t40_csi_first_start_2558
src() {
	awk '/^static long regtrace_t40_csi_stream_direct\(/{p=1; b=""} p{b=b $0 "\n"} p&&/;$/&&!/{/&&!o{p=0} p&&/^{/{o=1} p&&/^}/{printf "%s", b; exit}' > "$T/fn.c" < "$1"
	r=0
	grep -q '^#define REGTRACE_CSI_DECOMPILER_STREAM_COUNT_OFFSET 0x27cU$' "$1" || { echo "$N: stream count is not +0x27c"; r=1; }
	grep -q '^#define REGTRACE_CSI_DECOMPILER_MIPI_COUNT_OFFSET 0x280U$' "$1" || { echo "$N: interface count is not +0x280"; r=1; }
	grep -qE '^#define REGTRACE_CSI_[A-Z_]* 0x26[48]U?$' "$1" && { echo "$N: a CSI word at +0x264 / +0x268 is back"; r=1; }
	tr -d '\n' < "$T/fn.c" | tr -s ' ' | grep -q 'stream_count = regtrace_get_u32(csi_dev, REGTRACE_CSI_DECOMPILER_STREAM_COUNT_OFFSET); if (!stream_count) {.*writel(0, regs0 + 0x0c); private_msleep(1); writel(interface_type, regs0 + 0x0c);' ||
		{ echo "$N: the first start is not gated by +0x27c == 0"; r=1; }
	return $r
}
T=$(mktemp -d) || exit 1; trap 'rm -rf "$T"' EXIT
src "$f" || exit 1
echo "$N: source ok"
if [ "$1" = --mutate ]; then
	k=0
	while read -r m; do
		sed "$m" "$f" > "$T/m.c"
		! cmp -s "$f" "$T/m.c" || { echo "$N: mutation does not apply: $m"; exit 1; }
		if src "$T/m.c" > /dev/null; then echo "$N: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^#define REGTRACE_CSI_DECOMPILER_STREAM_COUNT_OFFSET 0x27cU/#define REGTRACE_CSI_DECOMPILER_STREAM_COUNT_OFFSET 0x264U/
s/^#define REGTRACE_CSI_DECOMPILER_MIPI_COUNT_OFFSET 0x280U/#define REGTRACE_CSI_DECOMPILER_MIPI_COUNT_OFFSET 0x268U/
s/^    if (!stream_count) {/    if (stream_count) {/
s/^        writel(interface_type, regs0 + 0x0c);//
MUT
	echo "$N: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_csi_first_start_2558.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -8; echo "$N: oracle FAIL"; exit 1; }
echo "$N: oracle ok (stock == ours)"
