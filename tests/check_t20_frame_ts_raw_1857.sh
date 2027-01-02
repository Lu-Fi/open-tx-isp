#!/bin/sh
# openimp #1857: the T10/T20 frame time stamp (frame_channel_video_irq_notify, shared T10/T20 source) uses
# CLOCK_MONOTONIC_RAW in both builds, like stock getrawmonotonic (tx-isp-t20.ko 0x21d8/0x21dc, tx-isp-t10.ko
# 0x2098/0x209c).  The 7.x path stamped with ktime_get_ns() (CLOCK_MONOTONIC), so libimp/timps saw another clock than
# on 3.10 and on the T31 7.x port.  Source guard: frame_channel_video_irq_notify stamps with osdep_vb_stamp_raw(), whose
# 7.x form calls ktime_get_raw_ns() and whose 3.10 form calls getrawmonotonic(), and no non-raw clock read is left.
F=${1:-"$(dirname "$0")/../driver/t20/sdk/source/tx-isp-frame-channel.c"}
O=${2:-"$(dirname "$0")/../driver/t20/tx_isp_t20_osdep_video.h"}
[ -f "$F" ] && [ -f "$O" ] || { echo "FAIL: $F missing"; exit 1; }
body=$(awk '/frame_channel_video_irq_notify\(/ && /\{?$/ && !/;/{f=1} f{print} f&&/^}/{exit}' "$F" | sed -e 's://.*$::' -e 's:/\*.*\*/::')
[ -n "$body" ] || { echo "FAIL: frame_channel_video_irq_notify not found in $F"; exit 1; }
printf '%s\n' "$body" | grep -q 'osdep_vb_stamp_raw(&buf->vb);' || { echo "FAIL: the frame is not stamped with osdep_vb_stamp_raw (#1857)"; exit 1; }
form() { awk -v w="$1" '/^#ifdef TX_ISP_T20_K7/{k=1} /^#else/{k=2} k==w&&/^static inline void osdep_vb_stamp_raw\(/{f=1} f{print} f&&/^}/{exit}' "$O" | sed -e 's:/\*.*\*/::'; }
k7=$(form 1)
old=$(form 2)
printf '%s\n' "$k7" | grep -q 'vb->timestamp = ktime_get_raw_ns();' ||
	{ echo "FAIL: 7.x frame time stamp is not ktime_get_raw_ns() (stock getrawmonotonic 0x21d8, #1857)"; exit 1; }
printf '%s\n' "$old" | grep -q 'getrawmonotonic(&ts);' ||
	{ echo "FAIL: 3.10 frame time stamp is not getrawmonotonic (#1857)"; exit 1; }
if printf '%s\n' "$body" "$k7" "$old" | grep -Eq 'ktime_get_ns\(|ktime_get\(\)|ktime_get_ts|do_gettimeofday|ktime_get_real|ktime_get_boot'; then
	echo "FAIL: frame_channel_video_irq_notify reads a non-raw clock (#1857)"; exit 1
fi
echo "check_t20_frame_ts_raw_1857: ok"
