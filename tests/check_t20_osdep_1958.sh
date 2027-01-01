#!/bin/sh
# check_t20_osdep_1958.sh [--mutate]: in the T10 / T20 driver only Kbuild and the *osdep* files ask which kernel is built
# (openimp #1958, docs/DRIVER_LAYOUT.md).  The files below are not done yet: their number may only fall.
set -e
D=$(cd "$(dirname "$0")/../driver" && pwd)
LEFT='t20/sdk/source/tx-isp-frame-channel.c 24
t20/sdk/source/tx-isp-frame-channel.h 2
t20/sdk/source/tx-isp-device.c 10
t20/sdk/tx-isp-device.c 7'
run() {	# run DIR: 0 = rule kept
	(cd "$1" && grep -cE '^[[:space:]]*#[[:space:]]*(if|elif|ifdef|ifndef).*(LINUX_VERSION_CODE|KERNEL_VERSION|TX_ISP_T20_K7)' \
		$(find t10 t20 -name '*.[ch]' ! -name '*osdep*' ! -name '*.mod.c') || true) | awk -F: -v l="$LEFT" '
		BEGIN { n = split(l, a, "\n"); for (i = 1; i <= n; i++) { split(a[i], b, " "); max[b[1]] = b[2] } }
		$2 > max[$1] + 0 { print "FAIL: " $1 " asks for the kernel version at " $2 " places, allowed " max[$1] + 0 ": use tx_isp_t20_osdep.h"; r = 1 }
		END { exit r }'
}
run "$D"
if [ "$1" = --mutate ]; then
	w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
	for f in t20/tx_isp_t20_ae.c t20/sdk/source/tx-isp-device.c t10/tx_isp_t10_fw.c; do
		rm -rf "$w/d"; mkdir "$w/d"; cp -r "$D/t10" "$D/t20" "$w/d/"
		echo '#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 4, 0)' >> "$w/d/$f"
		run "$w/d" > /dev/null && { echo "FAIL: a version place in $f is not seen"; exit 1; }
	done
fi
echo "check_t20_osdep_1958: ok"
