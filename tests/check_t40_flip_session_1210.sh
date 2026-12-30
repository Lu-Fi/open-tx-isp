#!/bin/sh
# check_t40_flip_session_1210.sh [--mutate] [driver/t40]   (Lu-Fi/openimp#1210)
# Source guard: an ISP H/V flip set in one session must not survive into the next one.  Vendor
# tx-isp-t40.ko 1.3.1 tisp_main_init -> Tzn_Msca_init_cfg (0x6bef4) memsets mscaler_s0 (hv_flip 0), so
# the next Tzn_Msca_cfg_load writes an unflipped 0x1602c.  The open driver must clear the flip bits (0x77)
# of the 0x1602c shadow value at the last close of /dev/tx-isp (not in the TISP bootstrap at the first ch0
# stream on, which runs after an application's SetHVFLIP and would drop a flip set before stream on).
# --mutate: the check must fail on a copy without the clear.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
check() {
	body=$(awk '/^static int regtrace_tx_isp_release\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t40_flip_session_1210: release function not found"; return 1; }
	l=$(echo "$body" | grep -n 'atomic_dec_return(&regtrace_tx_isp_open_count) <= 0' | head -1 | cut -d: -f1)
	c=$(echo "$body" | grep -n '^        t40_session_end();' | head -1 | cut -d: -f1)
	awk '/^static void t40_session_end\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1" | grep -q 'regtrace_t40_msca_cfg_1602c_value &= ~0x77U;' || c=
	[ -n "$l" ] && [ -n "$c" ] && [ "$l" -lt "$c" ] || { echo "check_t40_flip_session_1210: flip bits not cleared at the last close ($l/$c)"; return 1; }
	b=$(awk '/^static int regtrace_tisp_main_init_msca_oem_order\(uint32_t width,$/{p=1} p{print} p&&/^}/{exit}' "$1")
	echo "$b" | grep -q 'regtrace_t40_msca_cfg_1602c_value &= ~0x77U;' && { echo "check_t40_flip_session_1210: flip cleared in the stream-on bootstrap (drops a flip set before stream on)"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	sed 's/regtrace_t40_msca_cfg_1602c_value &= ~0x77U;/(void)0;/' "$f" > "$tmp/tx_isp_t40_recovered.c"
	if check "$tmp/tx_isp_t40_recovered.c" >/dev/null; then echo "check_t40_flip_session_1210: mutation not detected"; rm -rf "$tmp"; exit 1; fi
	rm -rf "$tmp"
fi
echo "check_t40_flip_session_1210: ok"
