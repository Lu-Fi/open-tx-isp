#!/bin/sh
# openimp #1305: the five sensor-subdev loops of the lifted T40 tx_isp_unlocked_ioctl skip -ENOIOCTLCMD (-515)
# answers like the vendor tx-isp-t40.ko (li s5,-515 at 0x12488 0x125ec 0x126ac 0x12ae4, li s4,-515 at 0x12b98).
# Text guard: the loop command setup (0x2000002/3/4/11/12) must be followed by the -515 load. --mutate: guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t40/tx_isp_t40_recovered.c
check() {
	awk '
	/^int64_t tx_isp_unlocked_ioctl\(.*\)$/ { infn = 1; next }
	infn && /^}/ { infn = 0 }
	infn {
		if ($0 ~ /^    s4 = 0x2000002;/ || $0 ~ /^    s4 = 0x2000003;/ || $0 ~ /^    s4 = 0x2000004;/ || $0 ~ /^    s4 = 0x2000012;/) { want = "s5"; pend = 1; next }
		if ($0 ~ /^    s3 = 0x2000011;/) { want = "s4"; pend = 1; next }
		if (pend) { if ($0 ~ "^    " want " = \\(uintptr_t( \\*)?\\)-515;") ok++; pend = 0 }
	}
	END { if (ok != 5) { print "FAIL: " ok+0 " of 5 loops load -515"; exit 1 } print "t40_ioctl_enoioctlcmd_1305: PASS (5 of 5 loops)" }' "$1"
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT
	for n in 1 2 3 4 5; do
		awk -v n=$n '/-515;  \/\* OEM li s[45]/ { c++; if (c == n) next } { print }' $SRC > $T/m.c
		if check $T/m.c >/dev/null 2>&1; then echo "FAIL: mutation $n survived"; exit 1; fi
	done
	echo "t40_ioctl_enoioctlcmd_1305: 5/5 mutations killed"
else
	check $SRC
fi
