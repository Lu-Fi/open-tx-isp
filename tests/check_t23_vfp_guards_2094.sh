#!/bin/sh
# check_t23_vfp_guards_2094.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2094, #2199)
# The vendor frame path (frame_path=1, forced by fast_start=1) has the guards of the default path: QBUF inside rmem,
# scaler geometry before tisp_channel_main_attr_set, GET_FMT without kernel stack bytes, REQBUFS counts its records
# before it frees them.  tx_isp_vin_activate_subdev holds the VIN mutex (stock 0x3bd8, vin + 232).
# The return codes run on a camera (audit); t23_vfp_oracle compares the unguarded behaviour with the stock ko.
N=check_t23_vfp_guards_2094
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-$(dirname "$0")/../driver/t23}; C=$D/tx_isp_t23_core.c
[ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/{q=0} q&&/^{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"; }
order() { awk 'BEGIN{for(i=1;i<ARGC;i++)a[i]=ARGV[i]; n=ARGC-1; ARGC=1; k=1} k<=n && index($0, a[k]){k++} END{exit !(k>n)}' "$@"; }
run() {
	body "$1" 'static __always_inline long t23_vfc_qbuf(' > "$W/q"
	order 'FC32(vb, 0x48) != 0' '(index != 0 || t23_ivdc_direct_mode == 0) && tx_isp_qbuf_phys_check(b[0xd], b[0xe])' 'tx_isp_qbuf_reject(' 'if (bad)' 'return bad;' 'private_dma_sync_single_for_device(' '0x12345678' < "$W/q" || { echo "QBUF: no rmem check before the first use of the address"; return 1; }
	awk '/case 0x3000002:	/{p=1} /case 0x3000003:	/{exit} p' "$1" | order 'attr[12] = ' 'if (regtrace_t23_source_sensor_width && regtrace_t23_source_sensor_height)' 'regtrace_t23_msca_attr_check(FC8(ctx, 4), attr, FC32(direction, 4), FC32(direction, 8))' 'return bad;' 'tisp_channel_main_attr_set(' || { echo "SET_FMT: no geometry check before the MSCA"; return 1; }
	body "$1" 'static int32_t frame_channel_vidioc_get_fmt(' | order 'memset(&format, 0, sizeof(format));' 'TX_ISP_FRAME_EVENT_GET_FORMAT' 'private_copy_to_user(' || { echo "GET_FMT: stack bytes"; return 1; }
	body "$1" 'static __always_inline long t23_vfc_reqbufs(' | order 'if (got < n) {' 'num_buffers)) += got;' '__vb2_queue_free(q, got);' 'return -ENOMEM;' || { echo "REQBUFS: short allocation"; return 1; }
	body "$1" 'int32_t tx_isp_vin_activate_subdev(' | order 'private_mutex_lock((struct mutex *)vin->mlock);' 'vin->state = 2;' 'private_mutex_unlock((struct mutex *)vin->mlock);' 'vin->refcnt++;' || { echo "VIN activate: no mutex"; return 1; }
	grep -q 'private_mutex_\(un\)\?lock(NULL)' "$1" && { echo "a mutex call without a mutex"; return 1; }
	return 0
}
if [ $mut -eq 0 ]; then run "$C" || { echo "$N: FAIL"; exit 1; }; echo "$N: OK"; exit 0; fi
run "$C" > /dev/null || { echo "$N: base already fails"; exit 1; }
k=0; t=0
while IFS='|' read -r l m; do
	t=$((t + 1)); sed "$m" "$C" > "$W/c.c"; cmp -s "$C" "$W/c.c" && { echo "$N: mutation $l does not apply"; exit 1; }
	if run "$W/c.c" > /dev/null; then echo "$N: mutation $l survived"; else k=$((k + 1)); fi
done <<'MUT'
qbuf_unchecked|/t23_ivdc_direct_mode == 0) \&\& tx_isp_qbuf_phys_check/s/tx_isp_qbuf_phys_check(b\[0xd\], b\[0xe\])/0/
qbuf_ch0_only|/tx_isp_qbuf_phys_check(b\[0xd\]/s/index != 0/index == 0/
fmt_unchecked|/regtrace_t23_msca_attr_check(FC8(ctx, 4)/s/regtrace_t23_msca_attr_check(.*/0;/
fmt_stack|s/^    memset(&format, 0, sizeof(format));.*$//
reqbufs_leak|s/^.*num_buffers)) += got;$//
vin_null|s/private_mutex_lock((struct mutex \*)vin->mlock);/private_mutex_lock(NULL);/
MUT
[ $k = $t ] || { echo "$N --mutate: FAILED ($k of $t)"; exit 1; }
echo "$N --mutate: $k/$t source mutations killed"
