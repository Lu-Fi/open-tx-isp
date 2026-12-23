#!/bin/sh
# openimp #1857: the T10/T20 frame time stamp (frame_channel_video_irq_notify, shared T10/T20 source) uses
# CLOCK_MONOTONIC_RAW in both builds, like stock getrawmonotonic (tx-isp-t20.ko 0x21d8/0x21dc, tx-isp-t10.ko
# 0x2098/0x209c).  The 7.x path stamped with ktime_get_ns() (CLOCK_MONOTONIC), so libimp/timps saw another clock than
# on 3.10 and on the T31 7.x port.  Source guard: inside frame_channel_video_irq_notify the K7 branch calls
# ktime_get_raw_ns(), the 3.10 branch getrawmonotonic(), and no non-raw clock read is left.
F=${1:-"$(dirname "$0")/../driver/t20/sdk/source/tx-isp-frame-channel.c"}
[ -f "$F" ] || { echo "FAIL: $F missing"; exit 1; }
body=$(awk '/frame_channel_video_irq_notify\(/ && /\{?$/ && !/;/{f=1} f{print} f&&/^}/{exit}' "$F" | sed -e 's://.*$::' -e 's:/\*.*\*/::')
[ -n "$body" ] || { echo "FAIL: frame_channel_video_irq_notify not found in $F"; exit 1; }
k7=$(printf '%s\n' "$body" | awk '/^#ifdef TX_ISP_T20_K7/{k=1;next} k&&/^#else/{exit} k{print}')
old=$(printf '%s\n' "$body" | awk '/^#ifdef TX_ISP_T20_K7/{k=1;next} k&&/^#else/{e=1;next} e&&/^#endif/{exit} e{print}')
printf '%s\n' "$k7" | grep -q 'buf->vb.timestamp = ktime_get_raw_ns();' ||
	{ echo "FAIL: 7.x frame time stamp is not ktime_get_raw_ns() (stock getrawmonotonic 0x21d8, #1857)"; exit 1; }
printf '%s\n' "$old" | grep -q 'getrawmonotonic(&ts);' ||
	{ echo "FAIL: 3.10 frame time stamp is not getrawmonotonic (#1857)"; exit 1; }
if printf '%s\n' "$body" | grep -Eq 'ktime_get_ns\(|ktime_get\(\)|ktime_get_ts|do_gettimeofday|ktime_get_real|ktime_get_boot'; then
	echo "FAIL: frame_channel_video_irq_notify reads a non-raw clock (#1857)"; exit 1
fi
echo "check_t20_frame_ts_raw_1857: ok"
