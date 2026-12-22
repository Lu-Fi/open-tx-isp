#!/bin/sh
# T31 AWB cluster attribute (openimp #1791): the stock tisp_awb_set_cluster_awb_params (0x19670) takes the 0x28-byte
# attribute by value and stores _awb_cluster = { w0, w3..w9, w1, w2 }; tisp_awb_get_cluster_awb_params (0x196c8) is the
# inverse. Static check of the store order (+ a mutation that must be caught); the oracle hand specs
# tools/ko_emu/hand_t31/tisp_awb_{set,get}_cluster_awb_params.spec prove it against the vendor ko (oracle_auto).
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$HERE/../driver/t31/tx_isp_tuning.c
chk() {
	for m in 'int tisp_awb_set_cluster_awb_params(struct tisp_awb_cluster_attr attr)' \
		'_awb_cluster_head\[1\] = attr.w\[3\];' '_awb_cluster_head\[2\] = attr.w\[4\];' \
		'memcpy(_awb_cluster_tail, &attr.w\[5\], 5 \* sizeof(uint32_t));' \
		'_awb_cluster_tail\[5\] = attr.w\[1\];' '_awb_cluster_tail\[6\] = attr.w\[2\];' \
		'p\[1\] = _awb_cluster_tail\[5\];' 'p\[2\] = _awb_cluster_tail\[6\];' 'p\[3\] = _awb_cluster_head\[1\];' \
		'memcpy(&p\[5\], _awb_cluster_tail, 5 \* sizeof(uint32_t));' 'tisp_s_awb_cluster(cluster);'; do
		grep -q "$m" "$1" || { echo "missing: $m"; return 1; }
	done
	! grep -q '_awb_cluster_ext[12]' "$1" || { echo "extra _awb_cluster_ext words are back"; return 1; }
}
chk "$SRC" || { echo "t31_awb_cluster_1791: FAIL"; exit 1; }
T=$(mktemp); trap 'rm -f "$T"' EXIT
sed 's/_awb_cluster_tail\[5\] = attr.w\[1\];/_awb_cluster_tail[5] = attr.w[8];/' "$SRC" >"$T"
chk "$T" >/dev/null && { echo "t31_awb_cluster_1791: FAIL (mutation not detected)"; exit 1; }
for f in set get; do
	[ -s "$HERE/../tools/ko_emu/hand_t31/tisp_awb_${f}_cluster_awb_params.spec" ] || { echo "t31_awb_cluster_1791: FAIL (hand spec $f missing)"; exit 1; }
done
echo "t31_awb_cluster_1791: PASS"
