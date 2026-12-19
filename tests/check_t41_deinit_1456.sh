#!/bin/sh
# check_t41_deinit_1456.sh [--mutate]   (openimp #1456 + #1457, #1416 class)
# Stock T41 tisp_{bcsh,blc,dmsc,dpc,gamma,gib,hldc,msca,sdns,ysp}_deinit index their slot array without a check,
# free the slot, clear the PM hooks and return 0 for every channel.  Ours skips a slot it does not have (outside
# the array, or channel != 0 for the single-state blocks; stock reads the next .bss object there) and otherwise
# does the same: no -EINVAL return, hooks cleared, the runtime / state word cleared before the kfree (dmsc, sdns,
# ysp) like stock.  blc_info[1] / gamma_info[1] back clm_info / ccm_info: only channel 0 frees a BLC / gamma slot.
# Source guard on driver/t41/tx_isp_t41_recovered.c; oracle (T41_OEM_KO + T41_RECOVERED_O = this tree's
# #1457: ccm / clm / wdr / tmo deinit likewise (ccm_info / clm_info / ysp_info live in gamma_info[1] / blc_info[1] /
# wdr_info[1], so only channel 0 has those slots; ours-only extras kept: tmo stream stop, wdr/tmo DMA off).
# tx_isp_t41_recovered.o + python3 unicorn/pyelftools, else SKIP): tools/ko_emu/t33_binoracle.py per function,
# channel 0..3, slot NULL and live, vendor == ours.  --mutate: source mutants must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
FNS="bcsh blc dmsc dpc gamma gib hldc msca sdns ysp ccm clm wdr tmo"
body() { awk -v n="tisp_$2_deinit(" 'index($0, n) && $0 !~ /;[ \t]*$/ && $0 ~ /^[a-z]/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	for b in $FNS; do
		x=$(body "$1" $b); [ -n "$x" ] || { echo "check_t41_deinit_1456: tisp_${b}_deinit not found"; return 1; }
		echo "$x" | grep -q 'return -EINVAL' && { echo "check_t41_deinit_1456: tisp_${b}_deinit returns -EINVAL (stock 0)"; return 1; }
		echo "$x" | grep -q '^    return 0;$\|^	return 0;$' || { echo "check_t41_deinit_1456: tisp_${b}_deinit lacks return 0"; return 1; }
	done
	body "$1" dmsc | grep -q 'info->state_buffer = 0;' || { echo "check_t41_deinit_1456: dmsc state not cleared"; return 1; }
	for b in sdns ysp; do
		body "$1" $b | grep -q '\*(uint32_t \*)(void \*)(info + 4) = 0;' || { echo "check_t41_deinit_1456: $b runtime not cleared"; return 1; }
	done
	body "$1" blc | grep -q 'if (channel == 0 && blc_info\[0\]) {' || { echo "check_t41_deinit_1456: blc frees a channel-1 slot (= clm_info)"; return 1; }
	body "$1" gamma | grep -q 'if (channel == 0 && gamma_info\[0\]) {' || { echo "check_t41_deinit_1456: gamma frees a channel-1 slot (= ccm_info)"; return 1; }
	body "$1" wdr | grep -q 'info = chan_id == 0 ? (uint8_t \*)(uintptr_t)wdr_info\[0\] : NULL;' || { echo "check_t41_deinit_1456: wdr frees a channel-1 slot (= ysp_info)"; return 1; }
	body "$1" tmo | grep -q 'info = chan_id < ARRAY_SIZE(tmo_info) ?' || { echo "check_t41_deinit_1456: tmo slot check missing"; return 1; }
	body "$1" msca | grep -q '^    if (vinum == 0) {$' || { echo "check_t41_deinit_1456: msca shared teardown not for every channel"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for m in 's/^\(    info = chan_id < ARRAY_SIZE(gib_info) ?.*\)$/    if (chan_id >= 2) return -EINVAL;\n\1/' \
		 '/info->state_buffer = 0;/d' \
		 '0,/\*(uint32_t \*)(void \*)(info + 4) = 0;	\/\* stock clears/{/stock clears info->runtime/d}' \
		 's/^    if (vinum == 0) {$/    if (vinum != 0) return -EINVAL; {/' \
		 's/^    if (channel == 0 \&\& bcsh_info) {$/    if (channel) return -EINVAL; if (bcsh_info) {/' \
		 's/^	if (channel == 0 \&\& blc_info\[0\]) {$/	if (channel < ARRAY_SIZE(blc_info) \&\& blc_info[channel]) {/' \
		 's/^    info = chan_id == 0 ? (uint8_t \*)(uintptr_t)wdr_info\[0\] : NULL;$/    info = (uint8_t *)(uintptr_t)wdr_info[chan_id];/' \
		 's/^    info = vinum == 0 ? (uint8_t \*)(uintptr_t)clm_info : NULL;$/    if (vinum) return -EINVAL; info = (uint8_t *)(uintptr_t)clm_info;/'; do
		sed "$m" "$f" > "$T/m.c"; cmp -s "$f" "$T/m.c" && { echo "check_t41_deinit_1456: mutant did not apply: $m"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_deinit_1456: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_deinit_1456: $n/8 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_deinit_1456: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
for e in "bcsh bcsh_info 4" "blc blc_info 4" "dmsc dmsc_info 8" "dpc dpc_info 8" "gamma gamma_info 4" "gib gib_info 8" \
	 "hldc hldc_info 8" "msca msca_info 4" "sdns sdns_info 4 top_info_storage+4" "ysp ysp_info 4 wdr_info+4"; do
	set -- $e; fn=tisp_$1_deinit; L=$(grep -n "^[a-z].*\b$fn(" "$f" | grep -v ';' | head -1 | cut -d: -f1)
	python3 "$K/specgen.py" gen --ko "$T41_OEM_KO" --obj "$T41_RECOVERED_O" --src "$f" --func $fn --line "$L" --soc t41 --out "$T/g" >/dev/null 2>&1 ||
		{ echo "check_t41_deinit_1456: specgen $fn failed"; exit 1; }
	for mode in null live; do
		if [ $3 = 8 ]; then [ $mode = null ] && I="w:0:0 w:4:0" || I="p:0:64 p:4:64"; else [ $mode = null ] && I="w:0:0" || I="p:0:64"; fi
		{ echo "$fn $fn v0 r:0:3"; grep -v "^$fn \|^GLOBAL $2 \|^GLOBAL tpm_cb " "$T/g"; echo "GLOBAL $2 ${4:-$2} $3 $I"
		  echo "GLOBAL tpm_cb tpm_cb_storage 336"
		  [ $1 = msca ] && echo "GLOBAL mscaHardParTmp mscaHardParTmp_storage 12 p:0:16 p:4:16 p:8:16"; } > "$T/s"
		out=$(python3 "$K/t33_binoracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" "$T/s" --n "${N:-200}" 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_deinit_1456: oracle FAIL $fn $mode: $out"; exit 1; }
	done
done
for b in ccm clm wdr tmo; do
	for mode in null live; do
		[ $mode = null ] && P=w:0:0 || P=p:0:64; [ $mode = null ] && P2="w:0:0 w:4:0" || P2="p:0:64 p:4:64"
		case $b in
		ccm) g="GLOBAL ccm_info gamma_info+4 4 $P"; r="";;
		clm) g="GLOBAL clm_info blc_info+4 4 $P"; r="";;
		wdr) g="GLOBAL wdr_info wdr_info 4 $P"; r="# RUN-OURS system_reg_write tisp_wdr_process_deinit"
		     for h in R0 G0 B0 R1 G1 B1; do g="$g
GLOBAL wdr_hist_$h wdr_hist_$h 4"; done;;
		tmo) g="GLOBAL tmo_info tmo_info 8 $P2"; r="# RUN-OURS system_reg_write"
		     for h in statYOut statYSum statYNum statYNumLast diffLast2Later; do g="$g
GLOBAL $h $h 4"; done;;
		esac
		printf '%s\n' "tisp_${b}_deinit tisp_${b}_deinit v0 r:0:3" "$r" "# RUN-VENDOR private_kfree" \
			"ONOP t41_heapwatch_mark t41_tmo_stream_stop" "CALLS kfree:1" "$g" "GLOBAL tpm_cb tpm_cb_storage 336" | grep -v '^$' > "$T/s"
		out=$(python3 "$K/t33_binoracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" "$T/s" --n "${N:-200}" 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_deinit_1456: oracle FAIL tisp_${b}_deinit $mode: $out"; exit 1; }
	done
done
echo "check_t41_deinit_1456: oracle ok (14 functions, channel 0..3, slot NULL and live: vendor == ours)"
