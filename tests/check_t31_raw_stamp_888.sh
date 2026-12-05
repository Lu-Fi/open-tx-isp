#!/bin/sh
# check_t31_raw_stamp_888.sh [driver/t31] [--mutate]   (openimp #888)
# The vendor frame_chan_event stamps done frames with private_getrawmonotonic (CLOCK_MONOTONIC_RAW) and OpenIMP P0
# normalises the DQBUF stamp against CLOCK_MONOTONIC_RAW. fill_timeval_mono must use the raw clock on kernels >= 4.20
# (kernel 7); the older branches stay as they are (3.10 is already raw; 3.10 builds stay byte-identical).
# --mutate: run the check on a copy with the old ktime_get_ts64 call and expect a FAIL.
d=${1:-$(dirname "$0")/../driver/t31}
if [ "$2" = --mutate ]; then
	m=$(mktemp -d); cp "$d/tx_isp_module.c" "$m/"; sed -i 's/ktime_get_raw_ts64(&ts);/ktime_get_ts64(\&ts);/' "$m/tx_isp_module.c"
	if sh "$0" "$m" >/dev/null 2>&1; then echo "check_t31_raw_stamp_888: mutant not caught"; rm -rf "$m"; exit 1; fi
	rm -rf "$m"; echo "check_t31_raw_stamp_888: mutant caught"; exit 0
fi
t=$d/tx_isp_module.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31] [--mutate]" >&2; exit 2; }
f=$(awk '/^static inline void fill_timeval_mono\(struct timeval \*tv\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
[ -n "$f" ] || { echo "check_t31_raw_stamp_888: fill_timeval_mono not found"; exit 1; }
b=$(echo "$f" | awk '/^#if /{on=1;next} /^#elif/{exit} on')
if ! echo "$b" | grep -q 'ktime_get_raw_ts64(&ts);' || echo "$b" | grep -q 'ktime_get_ts64('; then
	echo "check_t31_raw_stamp_888: the >= 4.20 branch of fill_timeval_mono does not use ktime_get_raw_ts64"; exit 1
fi
echo "$f" | grep -q 'getrawmonotonic(&ts);' || { echo "check_t31_raw_stamp_888: 3.10 branch lost getrawmonotonic"; exit 1; }
echo "check_t31_raw_stamp_888: OK"
